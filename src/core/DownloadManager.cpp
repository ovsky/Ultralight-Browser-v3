#include "core/DownloadManager.h"
#include "core/Utils.h"

#include <algorithm>
#include <cstdlib>
#include <sstream>

#if defined(_WIN32)
#include <windows.h>
#include <shlobj.h>
#endif

namespace ulb {

DownloadManager::DownloadManager(std::filesystem::path download_dir)
    : download_dir_(download_dir.empty() ? DefaultDownloadsDir() : std::move(download_dir)) {
    std::error_code ec;
    std::filesystem::create_directories(download_dir_, ec);
}

DownloadManager::~DownloadManager() {
    std::lock_guard<std::mutex> lock(mtx_);
    for (auto& [id, stream] : streams_) {
        if (stream && stream->is_open()) stream->close();
    }
    streams_.clear();
}

std::filesystem::path DownloadManager::DefaultDownloadsDir() {
#if defined(_WIN32)
    PWSTR known = nullptr;
    if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_Downloads, 0, nullptr, &known)) && known) {
        std::filesystem::path p(known);
        CoTaskMemFree(known);
        return p;
    }
#endif
    const char* home = std::getenv("HOME");
    if (home) return std::filesystem::path(home) / "Downloads";
    return util::GetUserDataDir() / "Downloads";
}

std::string DownloadManager::SanitizeFilename(const std::string& raw) {
    std::string name = raw.empty() ? "download.bin" : raw;
    for (char& c : name) {
        if (c == '/' || c == '\\' || c == ':' || c == '*' || c == '?' || c == '"' || c == '<' || c == '>' || c == '|') {
            c = '_';
        }
    }
    return name;
}

std::filesystem::path DownloadManager::UniqueTargetPath(const std::string& filename) const {
    std::filesystem::path candidate = download_dir_ / filename;
    if (!std::filesystem::exists(candidate)) return candidate;
    auto stem = candidate.stem().string();
    auto ext = candidate.extension().string();
    for (int i = 1; i < 1000; ++i) {
        auto next = download_dir_ / (stem + " (" + std::to_string(i) + ")" + ext);
        if (!std::filesystem::exists(next)) return next;
    }
    return candidate;
}

void DownloadManager::SetOnChange(std::function<void()> cb) {
    std::lock_guard<std::mutex> lock(mtx_);
    on_change_ = std::move(cb);
}

void DownloadManager::Notify() {
    std::function<void()> cb;
    {
        std::lock_guard<std::mutex> lock(mtx_);
        cb = on_change_;
    }
    if (cb) cb();
}

DownloadManager::DownloadId DownloadManager::NextDownloadId(ultralight::View*) {
    std::lock_guard<std::mutex> lock(mtx_);
    return next_id_++;
}

bool DownloadManager::OnRequestDownload(ultralight::View*, DownloadId id, const ultralight::String& url) {
    {
        std::lock_guard<std::mutex> lock(mtx_);
        auto& rec = records_[id];
        rec.id = id;
        rec.url = url.utf8().data();
        rec.status = "requested";
        rec.started_at = util::NowIso8601();
    }
    Notify();
    return true;
}

void DownloadManager::OnBeginDownload(ultralight::View*, DownloadId id, const ultralight::String& url,
                                      const ultralight::String& filename, int64_t expected_content_length) {
    {
        std::lock_guard<std::mutex> lock(mtx_);
        auto& rec = records_[id];
        rec.id = id;
        rec.url = url.utf8().data();
        std::string raw_name = filename.utf8().data();
        if (raw_name.empty()) {
            auto slash = rec.url.rfind('/');
            raw_name = (slash != std::string::npos && slash + 1 < rec.url.size()) ? rec.url.substr(slash + 1) : "download.bin";
            auto q = raw_name.find('?');
            if (q != std::string::npos) raw_name = raw_name.substr(0, q);
        }
        rec.filename = SanitizeFilename(raw_name);
        rec.path = UniqueTargetPath(rec.filename);
        rec.expected_bytes = expected_content_length;
        rec.received_bytes = 0;
        rec.status = "downloading";
        rec.started_at = util::NowIso8601();

        auto stream = std::make_unique<std::ofstream>(rec.path, std::ios::binary | std::ios::trunc);
        if (stream->is_open()) {
            streams_[id] = std::move(stream);
        } else {
            rec.status = "failed";
        }
    }
    Notify();
}

void DownloadManager::OnReceiveDataForDownload(ultralight::View*, DownloadId id, ultralight::RefPtr<ultralight::Buffer> data) {
    if (!data || data->size() == 0) return;
    {
        std::lock_guard<std::mutex> lock(mtx_);
        auto it = streams_.find(id);
        auto rit = records_.find(id);
        if (it != streams_.end() && it->second && it->second->is_open() && rit != records_.end()) {
            it->second->write(static_cast<const char*>(data->data()), static_cast<std::streamsize>(data->size()));
            rit->second.received_bytes += static_cast<int64_t>(data->size());
        }
    }
    Notify();
}

void DownloadManager::OnFinishDownload(ultralight::View*, DownloadId id) {
    {
        std::lock_guard<std::mutex> lock(mtx_);
        if (auto it = streams_.find(id); it != streams_.end()) {
            if (it->second) it->second->close();
            streams_.erase(it);
        }
        if (auto rit = records_.find(id); rit != records_.end()) {
            rit->second.status = "completed";
        }
    }
    Notify();
}

void DownloadManager::OnFailDownload(ultralight::View*, DownloadId id) {
    {
        std::lock_guard<std::mutex> lock(mtx_);
        if (auto it = streams_.find(id); it != streams_.end()) {
            if (it->second) it->second->close();
            streams_.erase(it);
        }
        if (auto rit = records_.find(id); rit != records_.end()) {
            rit->second.status = "failed";
        }
    }
    Notify();
}

bool DownloadManager::OpenDownload(DownloadId id) const {
    std::filesystem::path target;
    {
        std::lock_guard<std::mutex> lock(mtx_);
        auto it = records_.find(id);
        if (it == records_.end()) return false;
        target = it->second.path;
    }
    return util::OpenPathInOS(target);
}

bool DownloadManager::RevealDownload(DownloadId id) const {
    std::filesystem::path target;
    {
        std::lock_guard<std::mutex> lock(mtx_);
        auto it = records_.find(id);
        if (it == records_.end()) return false;
        target = it->second.path;
    }
    return util::RevealPathInOS(target);
}

bool DownloadManager::CancelDownload(DownloadId id) {
    {
        std::lock_guard<std::mutex> lock(mtx_);
        if (auto it = streams_.find(id); it != streams_.end()) {
            if (it->second) it->second->close();
            streams_.erase(it);
        }
        if (auto rit = records_.find(id); rit != records_.end()) {
            rit->second.status = "cancelled";
        } else return false;
    }
    Notify();
    return true;
}

bool DownloadManager::RemoveDownload(DownloadId id) {
    {
        std::lock_guard<std::mutex> lock(mtx_);
        streams_.erase(id);
        if (records_.erase(id) == 0) return false;
    }
    Notify();
    return true;
}

void DownloadManager::ClearFinished() {
    {
        std::lock_guard<std::mutex> lock(mtx_);
        for (auto it = records_.begin(); it != records_.end();) {
            if (it->second.status != "downloading" && it->second.status != "requested") {
                it = records_.erase(it);
            } else {
                ++it;
            }
        }
    }
    Notify();
}

bool DownloadManager::HasActiveDownloads() const {
    std::lock_guard<std::mutex> lock(mtx_);
    for (const auto& [id, r] : records_) {
        if (r.status == "downloading" || r.status == "requested") return true;
    }
    return false;
}

std::string DownloadManager::GetDownloadsJson() const {
    std::lock_guard<std::mutex> lock(mtx_);
    std::ostringstream o;
    o << "[";
    bool first = true;
    for (auto it = records_.rbegin(); it != records_.rend(); ++it) {
        if (!first) o << ",";
        first = false;
        const auto& r = it->second;
        o << "{"
          << "\"id\":" << r.id << ","
          << "\"filename\":\"" << util::EscapeJson(r.filename) << "\","
          << "\"url\":\"" << util::EscapeJson(r.url) << "\","
          << "\"path\":\"" << util::EscapeJson(r.path.string()) << "\","
          << "\"expected\":" << r.expected_bytes << ","
          << "\"received\":" << r.received_bytes << ","
          << "\"status\":\"" << util::EscapeJson(r.status) << "\","
          << "\"startedAt\":\"" << util::EscapeJson(r.started_at) << "\""
          << "}";
    }
    o << "]";
    return o.str();
}

} // namespace ulb
