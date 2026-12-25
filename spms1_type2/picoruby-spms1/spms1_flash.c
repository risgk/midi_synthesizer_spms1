/*
 * R2P2 writes its files to the flash while the synth plays: around each erase and write (by --wrap, see r2p2.cmake),
 * the synth is asked to keep to what is in RAM, as the flash cannot be read meanwhile.
 */
#include <stddef.h>
#include <stdint.h>
#include "spms1_synth.h"

void __real_flash_range_erase(uint32_t flash_offs, size_t count);
void __real_flash_range_program(uint32_t flash_offs, const uint8_t *data, size_t count);

void __wrap_flash_range_erase(uint32_t flash_offs, size_t count) {
  spms1_flash_begin();
  __real_flash_range_erase(flash_offs, count);
  spms1_flash_end();
}

void __wrap_flash_range_program(uint32_t flash_offs, const uint8_t *data, size_t count) {
  spms1_flash_begin();
  __real_flash_range_program(flash_offs, data, count);
  spms1_flash_end();
}
