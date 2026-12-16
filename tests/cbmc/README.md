# Panda Firmware CBMC Formal Verification

Bounded model checking ([CBMC](https://github.com/diffblue/cbmc)) proofs for the pure C modules of Panda firmware.

## Run

```bash
OPENDBC_PATH=/path/to/opendbc ./tests/cbmc/run_cbmc.sh
```

`OPENDBC_PATH` is optional when `opendbc` is installed in Python or placed at `../opendbc_repo`.

## Coverage

| File | Target | Proved Properties |
| --- | --- | --- |
| `proof_can_ring.c` | `board/drivers/can_common.h` | Ring-buffer FIFO order, wrap-around, full-queue rejection, XOR checksum roundtrip & flip detection, `can_send` safety-hook gate + MPU window + OOB bus guard, harness orientation bijection |
| `proof_can_comms.c` | `board/can_comms.h` | Arbitrary 2-chunk CAN/CAN-FD reassembly, 64-byte chunked reads, small-chunk CAN-FD tail shift without overlap UB |
| `proof_spi.c` | `board/drivers/spi.h`, `board/crc.h` | IEEE 802.3 CRC-32 vector, symbolic `spi_process_request` length/CRC/buffer bounds over all 256 endpoints, repeat-ID idempotency, `spi_cs_rising` transfer state machine |
| `proof_main_comms.c` | `board/main_comms.h`, `board/sys/faults.h`, `board/drivers/bootkick.h`, `board/stm32h7/board.h` | Release-build (`!ALLOW_DEBUG`) control-handler bounds & car-mode gating (`0xc5`, `0xd1/0`, `0xdf`, `0xe7`, `0xf8`), `0xd3`/`0xd4` signature length bounds, permanent-fault latching, bootkick rising-edge & single-shot reset, Asius v0/v6 Cuatro ADC detection |
| `proof_flasher.c` | `board/flasher.h` | Soft-flasher control-handler bounds, sector-0 protection, lock enforcement, `comms_endpoint2_write` lock/NULL/upper-flash-bound enforcement |
| `proof_crypto.c` | `board/crypto/{sha,rsa}.c`, `board/bootstub.c` | FIPS 180-4 SHA-1(`"abc"`), `RSA_verify` parameter rejection, shift-UB-free SHA-1 and RSA big-endian loads, bootstub 1 MB STM32H7 flash length validation |
