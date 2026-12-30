// Copyright (c) 2026 Kevin Lee. Licensed under the GNU GPL v3. See LICENSE.

// Readings of the processor and the graphics unit that macOS does not offer itself.
#include "Firmware.h"
#include "Graphics.h"
#include "HostBridge.h"

extern "C" {
int cpu_number(void);
void mp_rendezvous_no_intrs(void (*action)(void *), void *argument); // runs on every thread of the processor at once
int rdmsr_carefully(uint32_t number, uint32_t *low, uint32_t *high); // 0 if the processor has the register
}

// iStat Menus asks for the clocks of the processor and the graphics unit only while a driver class with this name exists.
class com_intel_driver_EnergyDriver : public IOService {
    OSDeclareDefaultStructors(com_intel_driver_EnergyDriver)
};
OSDefineMetaClassAndStructors(com_intel_driver_EnergyDriver, IOService)

class UX582ProcessorReadings : public IOService {
    OSDeclareDefaultStructors(UX582ProcessorReadings)
    IOMemoryMap *package = nullptr;
    volatile bool asleep = false;
    mutable IOLock *reading = nullptr;
    mutable OSData *latest = nullptr; // the last reading
    mutable uint64_t readAt = 0;

    // The registers behind Intel Power Gadget that macOS does not offer itself. Intel's driver lets any program read and
    // write all registers and all memory. This is a fixed list, and only for reading. The README names the words.
    struct Registers {
        uint64_t package[6], bridge[3], graphics, request, threads[64][2];
    };
    static uint64_t msr(uint32_t number) {
        uint32_t low, high;
        return rdmsr_carefully(number, &low, &high) ? 0 : uint64_t(high) << 32 | low;
    }
    static void readThread(void *to) {
        auto &all = *static_cast<Registers *>(to);
        const int thread = cpu_number();
        if (thread < 0 || thread >= 64) return;
        all.threads[thread][0] = msr(0x19C); // its temperature
        all.threads[thread][1] = msr(static_cast<uint32_t>(all.request)); // the clock macOS asks for
    }
    OSObject *copyRegisters() const {
        static constexpr uint32_t Package[] = { 0x1A2, 0x1B1, 0x1B2, 0x614, 0x610, 0x64D };
        IOLockLock(reading);
        // Every reading interrupts all threads. Programs that ask more often share one.
        const uint64_t now = uptime();
        if (!asleep && (!latest || now - readAt >= 10)) {
            Registers all {};
            for (unsigned i = 0; i < 6; ++i) all.package[i] = msr(Package[i]);
            const IOVirtualAddress base = package->getVirtualAddress() - PackageBase;
            all.bridge[0] = *reinterpret_cast<volatile uint64_t *>(base + 0x59A0);
            all.bridge[1] = *reinterpret_cast<volatile uint32_t *>(base + 0x5998);
            all.bridge[2] = *reinterpret_cast<volatile uint32_t *>(base + 0x5948);
            if (all.bridge[2] >> 17 & 0x1FF) { // the graphics unit answers only while it is awake
                Graphics gpu(0xA008);
                const uint32_t wanted = gpu.map ? gpu.at(0xA008) : 0;
                if (wanted != UINT32_MAX) all.graphics = wanted;
            }
            all.request = msr(0x770) & 1 ? 0x774 : 0x199; // does the processor pick its clock itself?
            mp_rendezvous_no_intrs(readThread, &all);
            OSSafeReleaseNULL(latest);
            latest = OSData::withBytes(&all, sizeof(all));
            readAt = now;
        }
        if (latest) latest->retain();
        OSObject *const result = latest;
        IOLockUnlock(reading);
        return result;
    }

public:
    bool start(IOService *provider) override {
        if (!IOService::start(provider)) return false;
        auto bridge = OSDynamicCast(IOPCIDevice, provider);
        package = bridge ? mapPackage(bridge) : nullptr;
        reading = IOLockAlloc();
        if (!package || !reading) {
            IOService::stop(provider);
            return false;
        }
        joinPower(this, provider);
        registerService();
        auto name = OSTypeAlloc(com_intel_driver_EnergyDriver);
        if (name && name->init() && name->attach(this)) name->registerService();
        OSSafeReleaseNULL(name);
        return true;
    }
    void stop(IOService *provider) override {
        PMstop();
        IOService::stop(provider);
    }
    void free() override {
        OSSafeReleaseNULL(package);
        OSSafeReleaseNULL(latest);
        if (reading) IOLockFree(reading);
        IOService::free();
    }
    IOReturn setPowerState(unsigned long state, IOService *) override {
        asleep = !state;
        return kIOPMAckImplied;
    }
    // Both are read when a program asks for them by name. The graphics clock (GT_PERF_STATUS) is 0 while the unit sleeps.
    OSObject *copyProperty(const char *key) const override {
        if (key && !strcmp(key, "ProcessorRegisters")) return copyRegisters();
        if (!key || strcmp(key, "GraphicsMHz")) return IOService::copyProperty(key);
        const uint32_t status = *reinterpret_cast<volatile uint32_t *>(package->getVirtualAddress() + 0x5948 - PackageBase);
        return OSNumber::withNumber((status >> 17 & 0x1FF) * 50 / 3, 32);
    }
};
OSDefineMetaClassAndStructors(UX582ProcessorReadings, IOService)
