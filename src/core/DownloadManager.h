#pragma once

#include <Ultralight/Buffer.h>
#include <Ultralight/Listener.h>
#include <Ultralight/String.h>

#include <filesystem>
#include <fstream>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <unordered_map>

namespace ulb {

class DownloadManager : public ultralight::DownloadListener {
public:
    using DownloadId = ultralight::DownloadId;

    explicit DownloadManager(std::filesystem::path download_dir = {});
    ~DownloadManager() override;

    void SetOnChange(std::function<void()> cb);

    std::string GetDownloadsJson() const;
    bool OpenDownload(DownloadId id) const;
    bool RevealDownload(DownloadId id) const;
    bool CancelDownload(DownloadId id);
    bool RemoveDownload(DownloadId id);
    void ClearFinished();
    bool HasActiveDownloads() const;

    // ultralight::DownloadListener
    DownloadId NextDownloadId(ultralight::View* caller) override;
    bool OnRequestDownload(ultralight::View* caller, DownloadId id, const ultralight::String& url) override;
    void OnBeginDownload(ultralight::View* caller, DownloadId id, const ultralight::String& url,
                         const ultralight::String& filename, int64_t expected_content_length) override;
    void OnReceiveDataForDownload(ultralight::View* caller, DownloadId id, ultralight::RefPtr<ultralight::Buffer> data) override;
    void OnFinishDownload(ultralight::View* caller, DownloadId id) override;
    void OnFailDownload(ultralight::View* caller, DownloadId id) override;

private:
    struct Record {
        DownloadId id = 0;
        std::string url;
        std::string filename;
        std::filesystem::path path;
        int64_t expected_bytes = -1;
        int64_t received_bytes = 0;
        std::string status = "requested"; // requested | downloading | completed | failed | cancelled
        std::string started_at;
    };

    static std::filesystem::path DefaultDownloadsDir();
    static std::string SanitizeFilename(const std::string& raw);
    std::filesystem::path UniqueTargetPath(const std::string& filename) const;
    void Notify();

    std::filesystem::path download_dir_;
    mutable std::mutex mtx_;
    DownloadId next_id_ = 1;
    std::map<DownloadId, Record> records_;
    std::unordered_map<DownloadId, std::unique_ptr<std::ofstream>> streams_;
    std::function<void()> on_change_;
};

} // namespace ulb
