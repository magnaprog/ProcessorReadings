// The registers of the Intel graphics unit.
#pragma once
#include <IOKit/pci/IOPCIDevice.h>

struct Graphics {
    IOService *found = nullptr;
    IOMemoryMap *map = nullptr;
    explicit Graphics(uint32_t last) { // the highest offset the caller uses
        auto name = IOService::nameMatching("IGPU");
        found = name ? IOService::copyMatchingService(name) : nullptr;
        OSSafeReleaseNULL(name);
        auto gpu = OSDynamicCast(IOPCIDevice, found);
        map = gpu ? gpu->mapDeviceMemoryWithIndex(0) : nullptr;
        if (map && map->getLength() <= last) OSSafeReleaseNULL(map);
    }
    ~Graphics() {
        OSSafeReleaseNULL(map);
        OSSafeReleaseNULL(found);
    }
    volatile uint32_t &at(uint32_t offset) { return *reinterpret_cast<volatile uint32_t *>(map->getVirtualAddress() + offset); }
};
