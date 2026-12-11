#include <windows.h>
#include <cstdint>
#include <iostream>
#include <vector>

// This host is only for verifying that:
// 1) the DLL actually loads into the target process (DLL signals via event)
// 2) the signature patching algorithm works on a local buffer
//
// It does NOT scan/patch arbitrary other processes.

static constexpr wchar_t kEventName[] = L"Local\\FateInjectorTest_ARM32_PatchEvent";

// Pattern (with wildcard at byte index 2):
// 81 FB ?? 32 53 10 03 EB D3 73 0C 2B
static constexpr uint8_t kPattern[] = {
    0x81, 0xFB, 0x00, 0x32, 0x53, 0x10, 0x03, 0xEB, 0xD3, 0x73, 0x0C, 0x2B
};

// Mask: 0 = wildcard, 1 = exact match. Wildcard for the 3rd byte.
static constexpr uint8_t kMask[] = {
    1, 1, 0, 1, 1, 1, 1, 1, 1, 1, 1, 1
};

// Patch last two bytes: 0C 2B -> 01 20
static constexpr uint8_t kPatchLast2[] = {0x01, 0x20};

static bool MarkerFileExists()
{
    wchar_t tempPath[MAX_PATH]{};
    if (GetTempPathW(MAX_PATH, tempPath) == 0) return false;

    wchar_t markerPath[MAX_PATH]{};
    if (wcscpy_s(markerPath, tempPath) != 0) return false;
    if (wcscat_s(markerPath, L"FateInjectorTestDLL_ARM32_loaded.txt") != 0) return false;

    DWORD attrs = GetFileAttributesW(markerPath);
    return attrs != INVALID_FILE_ATTRIBUTES;
}

static size_t PatchBuffer(std::vector<uint8_t>& buffer)
{
    const size_t patLen = sizeof(kPattern);
    const size_t minPatchCount = 2; // user says it appears twice
    size_t patched = 0;

    if (buffer.size() < patLen) return 0;

    for (size_t i = 0; i + patLen <= buffer.size(); ++i)
    {
        bool match = true;
        for (size_t j = 0; j < patLen; ++j)
        {
            if (kMask[j] == 0) continue; // wildcard
            if (buffer[i + j] != kPattern[j]) { match = false; break; }
        }

        if (!match) continue;

        // Patch the last two bytes of the matched sequence.
        buffer[i + 10] = kPatchLast2[0];
        buffer[i + 11] = kPatchLast2[1];

        ++patched;
        if (patched >= minPatchCount) break;
    }

    return patched;
}

int main()
{
    // Put the pattern twice into a local buffer so the same patch logic can find it.
    // Wildcard byte (index 2) can be anything; we use 0xAA.
    std::vector<uint8_t> buffer = {
        0x81, 0xFB, 0xAA, 0x32, 0x53, 0x10, 0x03, 0xEB, 0xD3, 0x73, 0x0C, 0x2B,
        0x81, 0xFB, 0xBB, 0x32, 0x53, 0x10, 0x03, 0xEB, 0xD3, 0x73, 0x0C, 0x2B,
    };

    std::wcout << L"[TestHost] Waiting for injected DLL signal..." << std::endl;

    HANDLE hEvent = OpenEventW(EVENT_MODIFY_STATE | SYNCHRONIZE, FALSE, kEventName);
    if (!hEvent)
    {
        std::wcout << L"[TestHost] Event not created yet by DLL. Creating it..." << std::endl;
        hEvent = CreateEventW(NULL, TRUE, FALSE, kEventName);
        if (!hEvent)
        {
            std::wcout << L"[TestHost] Failed to create event. GetLastError=" << GetLastError() << std::endl;
            return 1;
        }
    }

    // Wait up to 60 seconds.
    DWORD rc = WaitForSingleObject(hEvent, 60'000);
    if (rc != WAIT_OBJECT_0)
    {
        std::wcout << L"[TestHost] Timeout waiting for DLL signal. rc=" << rc << std::endl;
        std::wcout << L"[TestHost] Marker file present: " << (MarkerFileExists() ? L"yes" : L"no") << std::endl;
        return 2;
    }

    std::wcout << L"[TestHost] Signal received. Patching local buffer..." << std::endl;
    size_t patched = PatchBuffer(buffer);

    std::wcout << L"[TestHost] Patched matches: " << patched << std::endl;

    // Verify the last two bytes of each 12-byte pattern chunk.
    auto show = [&](size_t chunkIndex)
    {
        size_t base = chunkIndex * 12;
        std::wcout << L"  chunk " << chunkIndex << L": bytes[10..11] = "
                   << std::hex << (int)buffer[base + 10] << L" "
                   << std::hex << (int)buffer[base + 11] << std::dec << std::endl;
    };

    show(0);
    show(1);

    CloseHandle(hEvent);
    return 0;
}

