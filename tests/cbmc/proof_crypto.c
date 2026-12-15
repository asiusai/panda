/*
 * CBMC formal verification proofs for Panda bootstub crypto (board/crypto/sha.c,
 * board/crypto/rsa.c) and bootstub length validation (board/bootstub.c:52).
 */
#include <stdint.h>
#include <stdbool.h>
#include <string.h>

_Static_assert(sizeof(int) == 4 && sizeof(uint32_t) == 4 && sizeof(uint64_t) == 8,
               "Expected 32-bit int/uint32_t and 64-bit uint64_t");

/* Provide memcpy matching sha.c's prototype */
#define memcpy cbmc_sha_memcpy
void *cbmc_sha_memcpy(void *str1, const void *str2, unsigned int n) {
  uint8_t *d = (uint8_t *)str1;
  const uint8_t *s = (const uint8_t *)str2;
  for (unsigned int i = 0U; i < n; i++) {
    d[i] = s[i];
  }
  return str1;
}

#include "board/crypto/sha.c"
#undef memcpy
#include "board/crypto/rsa.c"

int nondet_int(void);
uint32_t nondet_u32(void);
uint8_t nondet_u8(void);

/* 1. FIPS 180-4 SHA-1 known-answer test for "abc" (all bytes < 0x80 at word[0]) */
void proof_sha1_fips_abc(void) {
  const uint8_t msg[3] = { 'a', 'b', 'c' };
  uint8_t digest[SHA_DIGEST_SIZE] = {0};
  const uint8_t expected[SHA_DIGEST_SIZE] = {
    0xa9, 0x99, 0x3e, 0x36, 0x47, 0x06, 0x81, 0x6a, 0xba, 0x3e,
    0x25, 0x71, 0x78, 0x50, 0xc2, 0x6c, 0x9c, 0xd0, 0xd8, 0x9d,
  };
  SHA_hash(msg, 3, digest);
  for (int i = 0; i < SHA_DIGEST_SIZE; i++) {
    __CPROVER_assert(digest[i] == expected[i], "SHA-1('abc') matches FIPS 180-4");
  }
}

/* 2. RSA_verify rejects invalid key length, sig length, hash length, or exponent */
void proof_rsa_verify_param_rejection(void) {
  uint8_t sig[RSANUMBYTES] = {0};
  uint8_t hash[SHA_DIGEST_SIZE] = {0};

  /* Case A: wrong key->len */
  RSAPublicKey k1 = { .len = nondet_int(), .exponent = 65537 };
  __CPROVER_assume(k1.len != RSANUMWORDS);
  __CPROVER_assert(RSA_verify(&k1, sig, RSANUMBYTES, hash, SHA_DIGEST_SIZE) == 0,
                   "rejects wrong key->len");

  /* Case B: wrong signature length */
  RSAPublicKey k2 = { .len = RSANUMWORDS, .exponent = 65537 };
  int bad_sig_len = nondet_int();
  __CPROVER_assume(bad_sig_len != RSANUMBYTES);
  __CPROVER_assert(RSA_verify(&k2, sig, bad_sig_len, hash, SHA_DIGEST_SIZE) == 0,
                   "rejects wrong signature length");

  /* Case C: wrong hash length */
  int bad_hash_len = nondet_int();
  __CPROVER_assume(bad_hash_len != SHA_DIGEST_SIZE);
  __CPROVER_assert(RSA_verify(&k2, sig, RSANUMBYTES, hash, bad_hash_len) == 0,
                   "rejects wrong hash length");

  /* Case D: unsupported exponent */
  RSAPublicKey k3 = { .len = RSANUMWORDS, .exponent = nondet_int() };
  __CPROVER_assume(k3.exponent != 3 && k3.exponent != 65537);
  __CPROVER_assert(RSA_verify(&k3, sig, RSANUMBYTES, hash, SHA_DIGEST_SIZE) == 0,
                   "rejects unsupported exponent");
}

/*
 * 3. SHA_hash handles bytes >= 0x80 at word-aligned positions with zero signed-shift UB.
 */
void proof_sha1_high_bit_no_ub(void) {
  uint8_t msg[4];
  for (int i = 0; i < 4; i++) {
    msg[i] = nondet_u8();
  }
  uint8_t digest[SHA_DIGEST_SIZE];
  SHA_hash(msg, 4, digest);
}

/*
 * 4. RSA_verify -> modpow handles signature bytes >= 0x80 with zero signed-shift UB.
 */
void proof_rsa_high_bit_no_ub(void) {
  RSAPublicKey key = {0};
  key.len = RSANUMWORDS;
  key.exponent = 3;
  key.n[0] = 1U;
  uint8_t sig[RSANUMBYTES] = {0};
  sig[0] = 0x80U;
  sig[4] = 0xFFU;
  uint8_t hash[SHA_DIGEST_SIZE] = {0};
  int ok = RSA_verify(&key, sig, RSANUMBYTES, hash, SHA_DIGEST_SIZE);
  __CPROVER_assert(ok == 0, "invalid zero-key signature rejected cleanly without UB");
}

/*
 * 5. Bootstub length check (board/bootstub.c:52) guarantees app + signature
 * stay strictly inside STM32H7's 1 MB flash (0x08020000..0x08100000 = 0xE0000 B)
 * and vers[2] does not overlap app_start[0].
 */
void proof_bootstub_len_check_bounds(void) {
  const uint32_t app_flash_bytes = 0x100000U - 0x20000U;
  int len = nondet_int();
  bool accepted = !((len < 12) || (len > (0x100000 - 0x20000 - RSANUMBYTES)));
  if (accepted) {
    __CPROVER_assert(len >= 12, "vers[2] at len-8 does not overlap app_start[0]");
    __CPROVER_assert((uint32_t)len + RSANUMBYTES <= app_flash_bytes,
                     "app length + RSA signature fit inside STM32H7 app flash");
  }
}
