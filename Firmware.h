// The ASUS device in ACPI (ATK) and its two methods for reading and setting things.
#pragma once
#include <IOKit/IOLib.h>
#include <IOKit/IOMessage.h>
#include <IOKit/IOService.h>
#include <IOKit/IOUserClient.h>
#include <IOKit/acpi/IOACPIPlatformDevice.h>

// A driver tells programs about a key or a change. The message carries the key and 0x100. Key 0 means: read again.
static constexpr UInt32 KeyNotice = iokit_vendor_specific_msg(0x582);

struct Firmware {
    IOACPIPlatformDevice *atk = nullptr;

    static bool matches(IOService *provider) {
        auto device = OSDynamicCast(IOACPIPlatformDevice, provider);
        if (!device) return false;
        OSObject *uid = nullptr;
        device->evaluateObject("_UID", &uid);
        auto name = OSDynamicCast(OSString, uid);
        const bool match = name && name->isEqualTo("ATK") && device->validateObject("WMNB") == kIOReturnSuccess;
        OSSafeReleaseNULL(uid);
        return match;
    }
    bool call(uint32_t method, uint32_t device, uint32_t value, uint32_t &result) {
        const uint32_t words[5] = { device, value, 0, 0, 0 };
        OSObject *args[] = {
            OSNumber::withNumber(0ULL, 32), OSNumber::withNumber(method, 32), OSData::withBytes(words, sizeof(words)),
        };
        const bool ok = args[0] && args[1] && args[2] &&
            atk->evaluateInteger("WMNB", &result, args, 3) == kIOReturnSuccess;
        for (OSObject *arg : args) OSSafeReleaseNULL(arg);
        return ok;
    }
    bool status(uint32_t device, uint32_t &value) { return call(0x53545344, device, 0, value); }   // DSTS
    bool request(uint32_t device, uint32_t value) {                                                // DEVS
        uint32_t result = 0;
        return call(0x53564544, device, value, result) && result == 1;
    }
};

// Only the user at the laptop and administrators may change anything.
static inline bool allowed() {
    return IOUserClient::clientHasPrivilege(current_task(), kIOClientPrivilegeLocalUser) == kIOReturnSuccess ||
        IOUserClient::clientHasPrivilege(current_task(), kIOClientPrivilegeAdministrator) == kIOReturnSuccess;
}

static inline uint64_t uptime() { // ms
    uint64_t now = 0;
    clock_get_uptime(&now);
    absolutetime_to_nanoseconds(now, &now);
    return now / 1000000;
}

static inline void tell(IOService *driver, uint32_t key) {
    driver->messageClients(KeyNotice, reinterpret_cast<void *>(static_cast<uintptr_t>(0x100 | key)));
}

// The fan driver tells the driver of the power limits which mode it reads, under its own lock.
static constexpr UInt32 ModeNotice = iokit_vendor_specific_msg(0x583);

// Hear about sleep and wake: setPowerState gets 0 before the provider goes to sleep and 1 once it is back.
static inline void joinPower(IOService *driver, IOService *provider) {
    static IOPMPowerState states[] = {
        { kIOPMPowerStateVersion1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
        { kIOPMPowerStateVersion1, kIOPMPowerOn, kIOPMPowerOn, kIOPMPowerOn, 0, 0, 0, 0, 0, 0, 0, 0 },
    };
    driver->PMinit();
    provider->joinPMtree(driver);
    driver->registerPowerDriver(driver, states, 2);
}
