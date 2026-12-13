#pragma once
#include "update_channel.hpp"
#include "update_manifest.hpp"
#include <atomic>
#include <functional>
#include <thread>
#include <filesystem>
#include "localization.hpp"
namespace ftools {
enum class UpdateState { Unconfigured, Idle, Checking, Current, Available, Failed,
    Downloading, Ready, Installing, Installed, RollbackReady, Restored };
enum class UpdateError { None, Network, Response, Manifest, Install };
struct UpdateStatus {
    UpdateState state=UpdateState::Unconfigured;
    UpdateError error=UpdateError::None;
    UpdateManifest release;
    bool canInstall=false, rollback=false;
    bool modLayout=false;
};
struct UpdateResponse { UpdateError error=UpdateError::None; std::string body; };
using UpdateFetch=std::function<UpdateResponse(std::string_view,const std::atomic_bool&)>;
UpdateResponse fetchUpdateManifest(std::string_view url,const std::atomic_bool& cancelled);
// Network calls stay on a single owned worker. poll() never waits on network IO.
// Destruction cancels and joins before code can be unloaded from the host DLL.
class Updater {
public:
    explicit Updater(std::string url=std::string(UpdateManifestUrl),UpdateFetch fetch=fetchUpdateManifest);
    ~Updater();
    Updater(const Updater&)=delete;
    Updater& operator=(const Updater&)=delete;
    void menuOpened(bool automatic,bool preview,Language language=Language::English);
    void check();
    void enableInstallation(std::filesystem::path root={},bool quiet=false);
    void install(Language language);
    void rollback(Language language);
    bool busy() const;
    void poll(bool visible=true);
    const UpdateStatus& status() const { return status_; }
private:
    std::string url_;
    UpdateFetch fetch_;
    UpdateStatus status_, result_;
    std::atomic_bool cancelled_{false}, finished_{false};
    std::thread worker_;
    bool opened_=false;
    std::filesystem::path root_;
    void* process_=nullptr;
    uint64_t lastWorkerPoll_=0;
    bool recoveryChecked_=false;
    bool quiet_=false;
    std::string operation_;
    void startWorker(const wchar_t* mode,UpdateState pending,Language language);
    void pollWorker();
};
}
