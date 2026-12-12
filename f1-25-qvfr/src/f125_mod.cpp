// SPDX-License-Identifier: MIT
// F1 25 for Sim-QVFR: stage 1 (the ladder's rungs 1 and 2 in the SDK's AGENTS.md section 4).
//
// What this stage does:
//   - adds F1 25 to the launcher (mod.json) and lists EA's anti-cheat, so Sim-QVFR stays off while it runs;
//   - when the core loads it in F1_25.exe: logs the exe's SHA-256 (to tell game builds apart), the launch mode, and
//     the OpenXR session's lifetime and frame rate;
//   - has_qvfr answers 0: the game renders exactly as it would without Sim-QVFR.
//
// What it never does: hook or patch the game's code, read or write the game's memory, change a file in the game's
// folder, or touch the anti-cheat. It installs no graphics hooks either: F1 25 is D3D12, and the core's per-draw
// services are D3D11 only, so drawing the focus views needs D3D12 hooks of the mod's own (stage 2, see README.md).
#include <windows.h>
#include <bcrypt.h>

#include <atomic>
#include <chrono>
#include <cstdio>
#include <string>
#include <vector>

#include "mod.hpp"
#include "mod_status.hpp"

namespace {

constexpr const char* kGameId = "f125";
constexpr uint64_t kFramesPerLogLine = 900;

sqvfr::Status g_status;

std::string narrow(const wchar_t* w) {
    if (!w || !*w)
        return {};
    const int n = WideCharToMultiByte(CP_UTF8, 0, w, -1, nullptr, 0, nullptr, nullptr);
    if (n <= 1)
        return {};
    std::string out(static_cast<size_t>(n - 1), '\0');
    WideCharToMultiByte(CP_UTF8, 0, w, -1, out.data(), n, nullptr, nullptr);
    return out;
}

// SHA-256 of this process's exe, as lowercase hex; empty on failure. Read-only: the file is opened for reading and
// shared, never changed.
std::string exe_sha256(std::string& pathOut) {
    std::vector<wchar_t> path(MAX_PATH);
    for (;;) {
        const DWORD n = GetModuleFileNameW(nullptr, path.data(), static_cast<DWORD>(path.size()));
        if (n == 0)
            return {};
        if (n < path.size())
            break;
        if (path.size() >= 32768)
            return {};
        path.resize(path.size() * 2);
    }
    pathOut = narrow(path.data());

    HANDLE file = CreateFileW(path.data(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr,
                              OPEN_EXISTING, FILE_FLAG_SEQUENTIAL_SCAN, nullptr);
    if (file == INVALID_HANDLE_VALUE)
        return {};

    std::string hex;
    BCRYPT_ALG_HANDLE alg = nullptr;
    BCRYPT_HASH_HANDLE hash = nullptr;
    if (BCryptOpenAlgorithmProvider(&alg, BCRYPT_SHA256_ALGORITHM, nullptr, 0) == 0 &&
        BCryptCreateHash(alg, &hash, nullptr, 0, nullptr, 0, 0) == 0) {
        std::vector<unsigned char> buf(1 << 20);
        DWORD got = 0;
        bool ok = true;
        while (ReadFile(file, buf.data(), static_cast<DWORD>(buf.size()), &got, nullptr) && got > 0) {
            if (BCryptHashData(hash, buf.data(), got, 0) != 0) {
                ok = false;
                break;
            }
        }
        unsigned char digest[32] = {};
        if (ok && BCryptFinishHash(hash, digest, sizeof digest, 0) == 0) {
            static const char* digits = "0123456789abcdef";
            for (unsigned char b : digest) {
                hex += digits[b >> 4];
                hex += digits[b & 15];
            }
        }
    }
    if (hash)
        BCryptDestroyHash(hash);
    if (alg)
        BCryptCloseAlgorithmProvider(alg, 0);
    CloseHandle(file);
    return hex;
}

class F125Mod final : public sqvfr::Mod {
public:
    explicit F125Mod(const SqvfrHost* host) : host_(host) {}

    // Stage 1: no QVFR of our own; the game renders as without Sim-QVFR.
    int32_t has_qvfr() override { return 0; }

    void instance_created(const wchar_t* /*ini*/, const wchar_t* mode) override {
        if (sqvfr::qvfr_off_test(host_, SQVFR_QVFR_OFF_TEST_START))
            sqvfr::qvfr_off(host_, SQVFR_QVFR_OFF_GAME_BUILD, "f125: forced by [experiment] qvfr_off_test");

        logFrames_ = sqvfr::setting_on(host_, "log_frames", true);

        std::string path;
        const std::string sha = exe_sha256(path);
        log("f125 mod 0.1.0 (stage 1, rendering untouched): exe " + (path.empty() ? std::string("?") : path));
        log("f125: exe sha256 " + (sha.empty() ? std::string("unavailable") : sha));
        log("f125: launch mode " + (narrow(mode).empty() ? std::string("?") : narrow(mode)) +
            "; has_qvfr 0, no graphics hooks, no game code or files touched");
        g_status.set("build", sha.empty() ? std::string("Running in F1 25 (exe hash unavailable)")
                                          : "Running in F1 25, exe " + sha.substr(0, 12));
    }

    void session_created(bool) override {
        log("f125: OpenXR session created");
        g_status.set("session", "VR session created");
    }

    void session_running(bool running) override {
        if (running) {
            frames_.store(0);
            windowFrames_ = 0;
            windowStart_ = std::chrono::steady_clock::now();
            log("f125: OpenXR session running");
            g_status.set("session", "VR session running");
        }
    }

    void session_destroyed() override {
        log("f125: OpenXR session destroyed after " + std::to_string(frames_.load()) + " frames");
        g_status.set("session", "Last VR session: " + std::to_string(frames_.load()) + " frames");
    }

    // Every xrEndFrame, on the game's OpenXR thread: count, and now and then log the rate. Nothing per draw.
    void frame_end() override {
        const uint64_t n = frames_.fetch_add(1) + 1;
        if (++windowFrames_ < kFramesPerLogLine)
            return;
        const auto now = std::chrono::steady_clock::now();
        const double s = std::chrono::duration<double>(now - windowStart_).count();
        const double fps = s > 0 ? windowFrames_ / s : 0;
        windowFrames_ = 0;
        windowStart_ = now;
        char line[128];
        std::snprintf(line, sizeof line, "VR session running, %.0f fps", fps);
        g_status.set("session", line);
        if (logFrames_) {
            std::snprintf(line, sizeof line, "f125: %llu frames, %.1f fps over the last %llu", static_cast<unsigned long long>(n),
                          fps, static_cast<unsigned long long>(kFramesPerLogLine));
            log(line);
        }
    }

private:
    void log(const std::string& line) const {
        if (host_->log)
            host_->log(SQVFR_LOG_INFO, line.c_str());
    }

    const SqvfrHost* host_;
    bool logFrames_ = true;
    std::atomic<uint64_t> frames_{0};
    uint64_t windowFrames_ = 0;  // frame_end's thread only
    std::chrono::steady_clock::time_point windowStart_ = std::chrono::steady_clock::now();
};

}  // namespace

extern "C" __declspec(dllexport) const SqvfrMod* sqvfr_mod_entry(const SqvfrHost* host) {
    if (!host || host->abi != SQVFR_ABI_VERSION || !host->gameId)
        return nullptr;
    if (std::strcmp(host->gameId, kGameId) != 0) {
        if (host->log) {
            const std::string why = std::string("f125 mod: refused: this process is '") + host->gameId +
                                    "', the mod serves only '" + kGameId + "'";
            host->log(SQVFR_LOG_INFO, why.c_str());
        }
        return nullptr;
    }
    static F125Mod mod(host);
    static const SqvfrMod table = sqvfr::mod_table(mod, kGameId);
    return &table;
}
