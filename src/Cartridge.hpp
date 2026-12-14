#pragma once

#include "common.hpp"

#include <memory>

struct __attribute__((packed)) CartridgeHeader {
    u8 entryPoint[4];      // 0100
    u8 nintendoLogo[0x30]; // 0104
    char title[16];        // 0134
    u16 newLicenseeCode;   // 0144
    u8 sgbFlag;            // 0146
    u8 cartridgeType;      // 0147
    u8 romSize;            // 0148
    u8 ramSize;            // 0149
};

#define ROM_START      0x0000
#define ROM_BANK_START 0x4000
#define ROM_END        0x8000

#define SRAM_START 0xa000
#define SRAM_END   0xc000

#define ROM_BANK_SIZE  0x4000
#define SRAM_BANK_SIZE 0x2000

class BankChip;

class Cartridge {
public:
    void load(std::string path);
    void save();

    u8 read(u16 addr);
    void write(u16 addr, u8 value);

public:
    std::unique_ptr<BankChip> bankChip;

    std::vector<u8> rom;
    std::vector<u8> ram;

    std::string savePath = "";
};

class BankChip {
public:
    inline BankChip(Cartridge& cart) : cart(cart) {}
    
    virtual u8   read(u16 addr);
    virtual void write(u16 addr, u8 value);

    inline u8 readRom(u32 addr) { return (addr < cart.rom.size()) ? cart.rom[addr] : 0; }
    inline u8 readRam(u32 addr) { return (addr < cart.ram.size()) ? cart.ram[addr] : 0; }
    inline void writeRam(u32 addr, u8 value) { if (addr < cart.ram.size()) cart.ram[addr] = value; }

public:
    Cartridge& cart;
};

class MBC1 : public BankChip {
public:
    inline MBC1(Cartridge& cart) : BankChip(cart) {}

    u8   read(u16 addr) override;
    void write(u16 addr, u8 value) override;

public:
    bool ramEnabled = false;
    bool bankSelect = false;
    u8 romBank = 0;
    u8 secondaryBank = 0;
};

class MBC2 : public BankChip {
public:
    inline MBC2(Cartridge& cart) : BankChip(cart) {}

    u8   read(u16 addr) override;
    void write(u16 addr, u8 value) override;

public:
    bool ramEnabled = false;
    u8 romBank = 1;
};

class MBC3 : public BankChip {
public:
    inline MBC3(Cartridge& cart) : BankChip(cart) {}

    u8   read(u16 addr) override;
    void write(u16 addr, u8 value) override;

public:
    bool ramEnabled = false;
    u8 romBank = 0;
    u8 ramBank = 0;
};

class MBC5 : public BankChip {
public:
    inline MBC5(Cartridge& cart) : BankChip(cart) {}

    u8   read(u16 addr) override;
    void write(u16 addr, u8 value) override;

public:
    bool ramEnabled = false;
    union {
        struct { u8 romBankLow, romBankHigh; };
        u16 romBank = 0;
    };
    u8 ramBank = 0;
};