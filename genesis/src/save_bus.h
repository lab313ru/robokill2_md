#ifndef SAVE_BUS_H
#define SAVE_BUS_H

#include <genesis.h>

/* SRAM shares the upper ROM window on the expanded cartridge. Expose
 * it only for the actual access. Caller arguments (including ROM data)
 * are evaluated before switching. Code, interrupts and PCM stay below
 * $200000 and the VBlank sprite DMA always sees the ROM mapping. */

static inline u8 save_readByte(u32 offset)
{
    SRAM_enable();
    u8 value=SRAM_readByte(offset);
    SRAM_disable();
    return value;
}

static inline void save_writeByte(u32 offset,u8 value)
{
    SRAM_enable();
    SRAM_writeByte(offset,value);
    SRAM_disable();
}

static inline u16 save_readWord(u32 offset)
{
    SRAM_enable();
    u16 value=SRAM_readWord(offset);
    SRAM_disable();
    return value;
}

static inline void save_writeWord(u32 offset,u16 value)
{
    SRAM_enable();
    SRAM_writeWord(offset,value);
    SRAM_disable();
}

static inline u32 save_readLong(u32 offset)
{
    SRAM_enable();
    u32 value=SRAM_readLong(offset);
    SRAM_disable();
    return value;
}

static inline void save_writeLong(u32 offset,u32 value)
{
    SRAM_enable();
    SRAM_writeLong(offset,value);
    SRAM_disable();
}

#endif
