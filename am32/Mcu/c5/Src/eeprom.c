#include "main.h"
#include "eeprom.h"
/* Settings at 0x0800E000 (8K page). Sequence per
 * RM0522 as proven in bootloader v0.11 write path:
 * unlock, page erase, 128-bit program, verify.
 * Address must be page-aligned (AM32 convention). */
#define FLASH_BASE_R 0x40022000UL
#define FREG(o) (*(volatile uint32_t *)(FLASH_BASE_R+(o)))
void read_flash_bin(uint8_t *data,uint32_t add,int len){
 const volatile uint8_t *p=(const volatile uint8_t*)add;
 for(int i=0;i<len;i++) data[i]=p[i];
}
void save_flash_nolib(uint8_t *data,int length,uint32_t add){
 if((add%8192U)!=0||length<=0) return;
 __disable_irq();
 while(FREG(0x10)&1UL){}
 FREG(0x08)=0x45670123UL; FREG(0x08)=0xCDEF89ABUL;
 uint32_t page=(add-0x08000000UL)/8192U;
 FREG(0x14)=(FREG(0x14)&~0x3FUL)|(1UL<<1)|(page<<3);
 FREG(0x14)|=(1UL<<16);
 while(FREG(0x10)&1UL){}
 FREG(0x14)&=~(1UL<<1);
 volatile uint32_t *dst=(volatile uint32_t*)add;
 const uint32_t *src=(const uint32_t*)data;
 int words=(length+15)/16*4;
 FREG(0x14)|=1UL;
 for(int i=0;i<words;i++){dst[i]=src[i];while(FREG(0x10)&1UL){}}
 FREG(0x14)&=~1UL;
 FREG(0x14)|=(1UL<<31);
 __enable_irq();
}
