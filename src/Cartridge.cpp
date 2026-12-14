#include "Cartridge.hpp"

#define KiB 1024

static u32 sramSizes[] = {
    0, 0,
    8 * KiB,
    32 * KiB,
    128 * KiB,
    64 * KiB
};

void Cartridge::load(std::string path) {
    if (savePath != "")
        save();

    auto op = readFile(path);
    if (!op) {
        std::print("Failed to load rom {}\n", path);
        return;
    }

    std::print("Loaded cartridge {}\n", path);
    rom = op.value();
    ram.clear();

    if (rom.size() - 0x100 < sizeof(CartridgeHeader))
        return;

    auto header = (CartridgeHeader*)(rom.data() + 0x100);

    u8 ramSize = (header->ramSize > 4) ? 4 : header->ramSize;
    ram.resize(sramSizes[ramSize]);

    std::print("SRAM: {} KiB\n", ram.size() / 1024);

    switch (header->cartridgeType) {
    default:
        std::print("Unknown cartridge type {}, assuming No MBC\n", header->cartridgeType);
    case 0:
        std::print("Cartridge type: No MBC\n");
        bankChip = std::make_unique<BankChip>(*this);
        break;
    case 1:
    case 2:
    case 3:
        std::print("Cartridge type: MBC1\n");
        bankChip = std::make_unique<MBC1>(*this);
        break;
    case 5:
    case 6:
        std::print("Cartridge type: MBC2\n");
        bankChip = std::make_unique<MBC2>(*this);
        break;
    case 0xf:
    case 0x10:
    case 0x11:
    case 0x12:
    case 0x13:
        std::print("Cartridge type: MBC3\n");
        bankChip = std::make_unique<MBC3>(*this);
        break;
    case 7:
    case 0x19:
    case 0x1a:
    case 0x1b:
    case 0x1c:
    case 0x1d:
    case 0x1e:
        std::print("Cartridge type: MBC5\n");
        bankChip = std::make_unique<MBC5>(*this);
        break;
    }

    if (ram.size() > 0) {
        u32 saveHash = 0;
        for (auto byte : rom)
            saveHash += byte;

        savePath = "save_" + hex32(saveHash) + ".bin";

        auto loadedSRam = readFile(savePath);
        if (loadedSRam && loadedSRam.value().size() == ram.size())
            memcpy(ram.data(), loadedSRam.value().data(), ram.size());
    } else
        savePath = "";
}

void Cartridge::save() {
    if (savePath != "")
        writeFile(savePath, ram);
}

u8 Cartridge::read(u16 addr) {
    if (bankChip)
        return bankChip->read(addr);
    return 0;
}

void Cartridge::write(u16 addr, u8 value) {
    if (bankChip)
        bankChip->write(addr, value);
}
    
u8 BankChip::read(u16 addr) {
    if (addr < ROM_END)
        return readRom(addr);
    return 0;
}

void BankChip::write(u16 addr, u8 value) {}

u8 MBC1::read(u16 addr) {
    bool bankingRam = cart.ram.size() > SRAM_BANK_SIZE;

    if (addr >= SRAM_START) {
        if (!ramEnabled)
            return 0;
        u32 bank = (bankingRam && bankSelect) ? secondaryBank : 0;
        return readRam((u32)(addr - SRAM_START) | (bank << 13));
    }

    u32 romBankNum = (!bankingRam ? (secondaryBank << 5) : 0) | romBank;

    if (addr < ROM_BANK_START) {
        u32 bank = bankSelect ? romBankNum : 0;
        return readRom((u32)addr | (bank << 14));
    }

    addr -= ROM_BANK_START;
    if ((romBankNum & 0x1f) == 0)
        romBankNum++;

    return readRom((u32)addr | (romBankNum << 14));
}

void MBC1::write(u16 addr, u8 value) {
    if (addr >= SRAM_START) {
        bool bankingRam = cart.ram.size() > SRAM_BANK_SIZE;
        u32 bank = (bankingRam && bankSelect) ? secondaryBank : 0;
        if (ramEnabled)
            writeRam((u32)(addr - SRAM_START) | (bank << 13), value);
        return;
    }

    switch (addr >> 13) {
    case 0: ramEnabled    = (value & 0xf) == 0xa; break;
    case 1: romBank       = value & 0x1f; break;
    case 2: secondaryBank = value & 3; break;
    case 3: bankSelect    = value & 1; break;
    }
}

u8 MBC2::read(u16 addr) {
    if (addr >= SRAM_START) {
        if (!ramEnabled) return 0;
        return readRam((addr - SRAM_START) & 0x1ff);
    }

    if (addr < ROM_BANK_START)
        return readRom(addr);

    u32 bank = romBank;
    if (bank == 0) bank++;
    return readRom((u32)(addr - ROM_BANK_START) | (bank << 14));
}

void MBC2::write(u16 addr, u8 value) {
    if (addr >= SRAM_START) {
        if (ramEnabled)
            writeRam((addr - SRAM_START) & 0x1ff, value & 0xf);
        return;
    }

    if (addr < ROM_BANK_START) {
        if (addr & 0x100) romBank = value & 0xf;
        else ramEnabled = (value & 0xf) == 0xa;
    }
}

u8 MBC3::read(u16 addr) {
    if (addr >= SRAM_START) {
        if (!ramEnabled) return 0;
        return readRam((u32)(addr - SRAM_START) | (ramBank << 13));
    }

    if (addr < ROM_BANK_START)
        return readRom(addr);

    u32 bank = romBank;
    if (bank == 0) bank++;

    return readRom((u32)(addr - ROM_BANK_START) | (bank << 14));
}

void MBC3::write(u16 addr, u8 value) {
    if (addr >= SRAM_START) {
        if (ramEnabled)
            writeRam((u32)(addr - SRAM_START) | (ramBank << 13), value);
        return;
    }
    switch (addr >> 13) {
    case 0: ramEnabled  = (value & 0xf) == 0xa; break;
    case 1: romBank     = value & 0x7f; break;
    case 2: ramBank     = value & 0x7; break;
    default:
    }
}

u8 MBC5::read(u16 addr) {
    if (addr >= SRAM_START) {
        if (!ramEnabled) return 0;
        return readRam((u32)(addr - SRAM_START) | (ramBank << 13));
    }

    if (addr < ROM_BANK_START)
        return readRom(addr);

    return readRom((u32)(addr - ROM_BANK_START) | (romBank << 14));
}

void MBC5::write(u16 addr, u8 value) {
    if (addr >= SRAM_START) {
        if (ramEnabled)
            writeRam((u32)(addr - SRAM_START) | (ramBank << 13), value);
        return;
    }
    switch (addr >> 12) {
    case 0:
    case 1: ramEnabled  = (value & 0xf) == 0xa; break;
    case 2: romBankLow  = value; break;
    case 3: romBankHigh = value & 1; break;
    case 4: ramBank     = value & 0xf; break;
    }
}