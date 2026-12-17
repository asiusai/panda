/*
 * CBMC formal verification proofs for Panda soft-flasher / bootstub
 * comms_control_handler() and comms_endpoint2_write() (board/flasher.h).
 */
#include "cbmc_panda_stubs.h"

typedef struct {
  uint8_t request_type;
  uint8_t request;
  uint16_t param1;
  uint16_t param2;
  uint16_t length;
} __attribute__((packed)) ControlPacket_t;

/* Model a small 256-byte app flash region so CBMC verifies real memory bounds */
#define CBMC_FLASH_WORDS 64U
static uint32_t cbmc_flash_mem[CBMC_FLASH_WORDS];

/* Minimal hardware stubs matching board/stm32h7/llflash.h semantics */
static bool cbmc_hw_flash_locked = true;
static uint32_t cbmc_erased_sectors = 0U;
static uint32_t cbmc_reset_count = 0U;
static uint32_t enter_bootloader_mode = 0U;
static uint8_t hw_type = 5U;

#define LED_RED 0U
#define LED_GREEN 1U
static void led_set(uint8_t led, bool on) { (void)led; (void)on; }

static bool flash_is_locked(void) { return cbmc_hw_flash_locked; }
static void flash_unlock(void) { cbmc_hw_flash_locked = false; }

/* Exact logic from board/stm32h7/llflash.h:13-22 */
static bool flash_erase_sector(uint8_t sector, bool is_unlocked) {
  if (sector != 0U && sector < 8U && is_unlocked) {
    cbmc_erased_sectors |= (1U << sector);
    return true;
  }
  return false;
}

/* Exact dereference semantics from board/stm32h7/llflash.h:24-29 */
static void flash_write_word(void *ptr, uint32_t data) {
  uint32_t *pp = (uint32_t *)ptr;
  *pp = data;
}

static void flush_write_buffer(void) {}
static void NVIC_SystemReset(void) { cbmc_reset_count++; }
static void flasher_peripherals_init(void) {}
static void gpio_usb_init(void) {}
static void led_init(void) {}
static void usb_init(void) {}
static void gpio_spi_init(void) {}
static void spi_init(void) {}
static void enable_interrupts(void) {}
static void hexdump(const uint8_t *d, int l) { (void)d; (void)l; }

typedef struct { bool has_spi; } flasher_board_t;
static flasher_board_t flasher_board = { .has_spi = true };
static flasher_board_t *current_board = &flasher_board;

#define APP_END_ADDRESS ((uintptr_t)&cbmc_flash_mem[CBMC_FLASH_WORDS])
#include "board/flasher.h"

/* Override APP_START_ADDRESS inside flasher.h test only via helper after include */
uint8_t nondet_u8(void);
uint16_t nondet_u16(void);

/*
 * 1. Flasher control handler: bounded response length, bootloader sector 0
 * never erased, erase rejected while locked.
 */
void proof_flasher_control_bounds(void) {
  prog_ptr = NULL;
  unlocked = false;
  cbmc_hw_flash_locked = true;
  cbmc_erased_sectors = 0U;

  ControlPacket_t req;
  req.request_type = nondet_u8();
  req.request = nondet_u8();
  req.param1 = nondet_u16();
  req.param2 = nondet_u16();
  req.length = nondet_u16();

  uint8_t resp[USBPACKET_MAX_SIZE];
  memset(resp, 0, sizeof(resp));

  int rlen = comms_control_handler(&req, resp);
  __CPROVER_assert(rlen >= 0 && (uint32_t)rlen <= USBPACKET_MAX_SIZE,
                   "flasher resp_len bounded by USBPACKET_MAX_SIZE");

  /* Sector 0 (bootstub) can NEVER be erased */
  __CPROVER_assert((cbmc_erased_sectors & 1U) == 0U, "sector 0 never erased");

  /* While locked, 0xb2 must NOT erase any sector */
  if (req.request == 0xb2U) {
    __CPROVER_assert(cbmc_erased_sectors == 0U, "locked flasher rejects 0xb2 erase");
  }
}

/*
 * 2. comms_endpoint2_write refuses writes while locked or when prog_ptr == NULL.
 */
void proof_flasher_ep2_locked_and_null_safe(void) {
  prog_ptr = NULL;
  unlocked = false;
  uint8_t payload[8] = { 1, 2, 3, 4, 5, 6, 7, 8 };
  comms_endpoint2_write(payload, sizeof(payload));
  __CPROVER_assert(prog_ptr == NULL, "locked write is a no-op");

  /* Even if unlocked is somehow set while prog_ptr is NULL, must not dereference NULL */
  unlocked = true;
  comms_endpoint2_write(payload, sizeof(payload));
  __CPROVER_assert(prog_ptr == NULL, "NULL prog_ptr write is a no-op");
}

/*
 * 3. comms_endpoint2_write stops at APP_END_ADDRESS and never writes past flash.
 */
void proof_flasher_ep2_upper_bound(void) {
  unlocked = true;
  prog_ptr = &cbmc_flash_mem[CBMC_FLASH_WORDS - 1U];
  uint8_t payload[8] = { 0x11, 0x22, 0x33, 0x44, 0x55, 0x66, 0x77, 0x88 };
  comms_endpoint2_write(payload, sizeof(payload));
  __CPROVER_assert(prog_ptr == &cbmc_flash_mem[CBMC_FLASH_WORDS],
                   "prog_ptr stops at exact end of app flash");
  __CPROVER_assert(cbmc_flash_mem[CBMC_FLASH_WORDS - 1U] == 0x44332211U,
                   "last in-bounds flash word written accurately");
}
