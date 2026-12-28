// The power registers of the processor, in the memory of the host bridge (PCI 0:0.0).
#pragma once
#include <IOKit/pci/IOPCIDevice.h>

static constexpr uint32_t PackageBase = 0x5930, PackageLength = 0x78;

static inline IOMemoryMap *mapPackage(IOPCIDevice *bridge) {
    const uint32_t registers = bridge->configRead32(0x48);
    if (registers == UINT32_MAX || !(registers & 1)) return nullptr;
    auto memory = IOMemoryDescriptor::withPhysicalAddress((registers & ~0x7FFFU) + PackageBase, PackageLength, kIODirectionInOut);
    auto map = memory ? memory->map(kIOMapInhibitCache) : nullptr;
    OSSafeReleaseNULL(memory);
    return map;
}
