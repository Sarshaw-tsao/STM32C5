#ifndef C5_EEPROM_H
#define C5_EEPROM_H
#include "stm32c5_common.h"
void save_flash_nolib(uint8_t *data,int length,uint32_t add);
void read_flash_bin(uint8_t *data,uint32_t add,int out_buff_len);
#endif
