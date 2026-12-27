
#include "flash_util.h"

#include "debug.h"

// OptionBytes
// RDPR, USER, Data0, Data1, WRPR0, WRPR1

void flash_read_option_bytes_data(uint8_t *out_data0, uint8_t *out_data1) {
    *out_data0 = OB->Data0 & 0xFF;
    *out_data1 = OB->Data1 & 0xFF;
}

void flash_write_option_bytes_data(uint8_t data0, uint8_t data1) {
    uint8_t backup_rdpr = OB->RDPR & 0xFF;
    uint8_t backup_user = OB->USER & 0xFF;
    uint8_t backup_wrpr0 = OB->WRPR0 & 0xFF;
    uint8_t backup_wrpr1 = OB->WRPR1 & 0xFF;

    FLASH_Unlock();
    FLASH_EraseOptionBytes();
    FLASH_ProgramOptionByteData((uint32_t)&OB->RDPR, backup_rdpr);
    FLASH_ProgramOptionByteData((uint32_t)&OB->USER, backup_user);
    FLASH_ProgramOptionByteData((uint32_t)&OB->Data0, data0);
    FLASH_ProgramOptionByteData((uint32_t)&OB->Data1, data1);
    FLASH_ProgramOptionByteData((uint32_t)&OB->WRPR0, backup_wrpr0);
    FLASH_ProgramOptionByteData((uint32_t)&OB->WRPR1, backup_wrpr1);
    FLASH_Lock();
}
