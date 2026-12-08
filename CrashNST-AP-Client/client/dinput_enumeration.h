#pragma once
#ifndef DIRECTINPUT_VERSION
#define DIRECTINPUT_VERSION 0x0800
#endif
#include <windows.h>
#include <dinput.h>
#include <atomic>
#include <memory>
#include <mutex>
#include <new>
#include <utility>
#include <vector>

class DirectInputEnumeration
{
  public:
    using Scan = HRESULT(STDMETHODCALLTYPE *)(IDirectInput8A *, DWORD, LPDIENUMDEVICESCALLBACKA, void *, DWORD);

    // a device change rescans at most once per interval, so a resetting USB device cannot trigger a scan loop
    explicit DirectInputEnumeration(ULONGLONG rescan_interval_ms = 5000) : rescan_interval_(rescan_interval_ms) {}

    void invalidate()
    {
        ++generation_;
    }

    HRESULT enumerate(Scan scan, IDirectInput8A *input, DWORD type, LPDIENUMDEVICESCALLBACKA callback, void *context,
                      DWORD flags)
    {
        if (!callback)
            return scan(input, type, callback, context, flags);
        const auto generation = generation_.load();
        std::shared_ptr<const Snapshot> cached;
        {
            std::lock_guard<std::mutex> guard(mutex_);
            if (snapshot_ && snapshot_->input == input && snapshot_->type == type && snapshot_->flags == flags &&
                (snapshot_->generation == generation || GetTickCount64() - snapshot_->scanned < rescan_interval_))
                cached = snapshot_;
        }
        if (cached)
        {
            for (auto device : cached->devices)
                if (callback(&device, context) == DIENUM_STOP)
                    break;
            return cached->result;
        }

        Capture capture{callback, context, true, false, {}};
        const auto scanned = GetTickCount64();
        const auto result = scan(input, type, collect, &capture, flags);
        if (SUCCEEDED(result) && capture.complete)
            try
            {
                auto snapshot = std::make_shared<Snapshot>(
                    Snapshot{input, type, flags, generation, scanned, result, std::move(capture.devices)});
                std::lock_guard<std::mutex> guard(mutex_);
                if (generation_.load() == generation)
                    snapshot_ = std::move(snapshot);
            }
            catch (const std::bad_alloc &)
            {
            }
        return result;
    }

  private:
    struct Snapshot
    {
        IDirectInput8A *input;
        DWORD type, flags;
        unsigned generation;
        ULONGLONG scanned;
        HRESULT result;
        std::vector<DIDEVICEINSTANCEA> devices;
    };
    struct Capture
    {
        LPDIENUMDEVICESCALLBACKA callback;
        void *context;
        bool complete;
        bool stopped;
        std::vector<DIDEVICEINSTANCEA> devices;
    };

    static BOOL CALLBACK collect(const DIDEVICEINSTANCEA *device, void *context)
    {
        auto &capture = *static_cast<Capture *>(context);
        if (!device || device->dwSize != sizeof(*device))
            capture.complete = false;
        if (capture.complete)
            try
            {
                capture.devices.push_back(*device);
            }
            catch (const std::bad_alloc &)
            {
                capture.complete = false;
            }
        if (!capture.stopped)
            capture.stopped = capture.callback(device, capture.context) == DIENUM_STOP;
        // keep collecting the snapshot after the game has found the device it wants.
        // a later poll can replay the full device list without touching USB again.
        return capture.stopped && !capture.complete ? DIENUM_STOP : DIENUM_CONTINUE;
    }

    const ULONGLONG rescan_interval_;
    std::mutex mutex_;
    std::shared_ptr<const Snapshot> snapshot_;
    std::atomic<unsigned> generation_{0};
};
