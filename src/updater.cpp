#include "updater.hpp"
#include "version.hpp"
#include <windows.h>
#include <winhttp.h>
#include <array>
#include <fstream>
#include <vector>
#include <algorithm>
#include "generated/update_worker.hpp"
namespace ftools {
namespace {
struct InternetHandle {
    HINTERNET value=nullptr;
    ~InternetHandle() { if(value) WinHttpCloseHandle(value); }
    operator HINTERNET() const { return value; }
};
std::wstring literal(std::wstring_view value) {
    std::wstring result=L"'";
    for(auto c:value) { result+=c; if(c==L'\'') result+=c; }
    return result+L"'";
}
std::wstring wide(std::string_view value) {
    const int count=MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,value.data(),static_cast<int>(value.size()),nullptr,0);
    std::wstring result(count,L'\0');
    if(count) MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,value.data(),static_cast<int>(value.size()),result.data(),count);
    return result;
}
std::wstring encoded(std::wstring_view value) {
    constexpr wchar_t alphabet[]=L"ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    const auto* data=reinterpret_cast<const unsigned char*>(value.data());
    const auto size=value.size()*sizeof(wchar_t); std::wstring out;
    for(size_t i=0;i<size;i+=3) {
        unsigned bits=unsigned(data[i])<<16;
        if(i+1<size) bits|=unsigned(data[i+1])<<8;
        if(i+2<size) bits|=data[i+2];
        out+=alphabet[bits>>18]; out+=alphabet[(bits>>12)&63];
        out+=i+1<size ? alphabet[(bits>>6)&63] : L'='; out+=i+2<size ? alphabet[bits&63] : L'=';
    }
    return out;
}
}
UpdateResponse fetchUpdateManifest(std::string_view url,const std::atomic_bool& cancelled) {
    std::string target(url);
    const auto started=GetTickCount64();
    for(int redirects=0;redirects<=5;++redirects) {
    url=target;
    if(!updateDownloadUrl(url)) return {UpdateError::Response,{}};
    const std::wstring wide(url.begin(),url.end());
    URL_COMPONENTS parts{}; parts.dwStructSize=sizeof parts;
    parts.dwHostNameLength=parts.dwUrlPathLength=parts.dwExtraInfoLength=DWORD(-1);
    if(!WinHttpCrackUrl(wide.c_str(),static_cast<DWORD>(wide.size()),0,&parts) || parts.nScheme!=INTERNET_SCHEME_HTTPS)
        return {UpdateError::Response,{}};
    std::wstring host(parts.lpszHostName,parts.dwHostNameLength);
    std::wstring path(parts.lpszUrlPath,parts.dwUrlPathLength);
    if(parts.dwExtraInfoLength) path.append(parts.lpszExtraInfo,parts.dwExtraInfoLength);
    if(cancelled) return {UpdateError::Network,{}};
    InternetHandle session{WinHttpOpen(L"FTools-update/1",WINHTTP_ACCESS_TYPE_DEFAULT_PROXY,
        WINHTTP_NO_PROXY_NAME,WINHTTP_NO_PROXY_BYPASS,0)};
    if(!session || !WinHttpSetTimeouts(session,3000,3000,3000,3000)) return {UpdateError::Network,{}};
    InternetHandle connection{WinHttpConnect(session,host.c_str(),parts.nPort,0)};
    if(!connection || cancelled) return {UpdateError::Network,{}};
    InternetHandle request{WinHttpOpenRequest(connection,L"GET",path.c_str(),nullptr,WINHTTP_NO_REFERER,
        WINHTTP_DEFAULT_ACCEPT_TYPES,WINHTTP_FLAG_SECURE)};
    if(!request) return {UpdateError::Network,{}};
    // Follow GitHub asset redirects explicitly, retaining TLS and the host allowlist.
    DWORD disabled=WINHTTP_DISABLE_REDIRECTS|WINHTTP_DISABLE_COOKIES|WINHTTP_DISABLE_AUTHENTICATION;
    if(!WinHttpSetOption(request,WINHTTP_OPTION_DISABLE_FEATURE,&disabled,sizeof disabled)) return {UpdateError::Network,{}};
    if(cancelled || !WinHttpSendRequest(request,L"Cache-Control: no-cache\r\n",DWORD(-1),
        WINHTTP_NO_REQUEST_DATA,0,0,0) || !WinHttpReceiveResponse(request,nullptr)) return {UpdateError::Network,{}};
    DWORD status=0, length=sizeof status;
    if(!WinHttpQueryHeaders(request,WINHTTP_QUERY_STATUS_CODE|WINHTTP_QUERY_FLAG_NUMBER,
        WINHTTP_HEADER_NAME_BY_INDEX,&status,&length,WINHTTP_NO_HEADER_INDEX)) return {UpdateError::Response,{}};
    if(status==301 || status==302 || status==303 || status==307 || status==308) {
        std::array<wchar_t,2049> location{}; DWORD bytes=static_cast<DWORD>(location.size()*sizeof(wchar_t));
        if(!WinHttpQueryHeaders(request,WINHTTP_QUERY_LOCATION,WINHTTP_HEADER_NAME_BY_INDEX,location.data(),&bytes,WINHTTP_NO_HEADER_INDEX))
            return {UpdateError::Response,{}};
        std::wstring_view next(location.data());
        std::string nextUrl;
        if(next.starts_with(L"/") && !next.starts_with(L"//")) nextUrl="https://"+std::string(host.begin(),host.end());
        for(auto c:next) { if(c>127) return {UpdateError::Response,{}}; nextUrl+=static_cast<char>(c); }
        if(!updateDownloadUrl(nextUrl) || GetTickCount64()-started>=15000) return {UpdateError::Response,{}};
        target=std::move(nextUrl); continue;
    }
    if(status!=200) return {UpdateError::Response,{}};
    std::string body;
    std::array<char,2048> buffer{};
    while(!cancelled && GetTickCount64()-started<15000) {
        DWORD read=0;
        if(!WinHttpReadData(request,buffer.data(),static_cast<DWORD>(buffer.size()),&read)) return {UpdateError::Network,{}};
        if(!read) return {UpdateError::None,std::move(body)};
        if(body.size()+read>UpdateManifestLimit) return {UpdateError::Manifest,{}};
        body.append(buffer.data(),read);
    }
    return {UpdateError::Network,{}};
    }
    return {UpdateError::Response,{}};
}
Updater::Updater(std::string url,UpdateFetch fetch):url_(std::move(url)),fetch_(std::move(fetch)) {
    if(!url_.empty()) {
        status_.state=updateHttpsUrl(url_) ? UpdateState::Idle : UpdateState::Failed;
        if(status_.state==UpdateState::Failed) status_.error=UpdateError::Response;
    }
}
Updater::~Updater() {
    cancelled_=true;
    if(worker_.joinable()) worker_.join();
    if(process_) CloseHandle(static_cast<HANDLE>(process_));
}
void Updater::menuOpened(bool automatic,bool preview,Language language) {
    if(!preview && !root_.empty() && !recoveryChecked_) {
        recoveryChecked_=true; std::error_code error;
        if(std::filesystem::exists(root_/L"FTools-update"/L"transaction.json",error))
            startWorker(L"Recover",UpdateState::RollbackReady,language);
    }
    if(opened_ || !automatic || preview) return;
    opened_=true; check();
}
void Updater::check() {
    poll();
    if(url_.empty() || !updateHttpsUrl(url_) || busy()) return;
    status_.state=UpdateState::Checking; status_.error=UpdateError::None; status_.release={};
    finished_=false;
    try {
        worker_=std::thread([this] {
            UpdateStatus result{UpdateState::Failed,UpdateError::Network,{}};
            try {
                const auto response=fetch_(url_,cancelled_);
                result.error=response.error;
                if(response.error==UpdateError::None) {
                    const auto manifest=parseUpdateManifest(response.body);
                    if(manifest && manifest->archive==updateArchiveUrl(manifest->version)) {
                        result.release=*manifest;
                        result.state=*updateVersion(manifest->version)>*updateVersion(Version) ? UpdateState::Available : UpdateState::Current;
                    } else result.error=UpdateError::Manifest;
                }
            } catch(...) { result.error=UpdateError::Network; }
            result_=std::move(result);
            finished_.store(true,std::memory_order_release);
        });
    } catch(...) { status_.state=UpdateState::Failed; status_.error=UpdateError::Network; }
}
void Updater::poll(bool visible) {
    if(worker_.joinable() && finished_.load(std::memory_order_acquire)) {
        worker_.join(); result_.canInstall=status_.canInstall; result_.rollback=status_.rollback;
        result_.modLayout=status_.modLayout; status_=std::move(result_);
    }
    if(visible || process_) pollWorker();
}
bool Updater::busy() const {
    return process_ || status_.state==UpdateState::Checking || status_.state==UpdateState::Downloading ||
        status_.state==UpdateState::Ready || status_.state==UpdateState::RollbackReady || status_.state==UpdateState::Installing;
}
void Updater::enableInstallation(std::filesystem::path root,bool quiet) {
    quiet_=quiet;
    if(root.empty()) {
        HMODULE module=nullptr; wchar_t file[32768]{};
        if(!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS|GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
            reinterpret_cast<LPCWSTR>(&fetchUpdateManifest),&module) || !GetModuleFileNameW(module,file,32768)) return;
        root=std::filesystem::path(file).parent_path();
    }
    root_=std::filesystem::absolute(root); status_.canInstall=true;
    // The modloader owns mod updates. Never start the legacy pair installer here.
    status_.modLayout=_wcsicmp(root_.filename().c_str(),L"mods")==0;
    if(status_.modLayout) { status_.canInstall=false; status_.rollback=false; root_.clear(); }
    if(status_.modLayout && url_==UpdateManifestUrl) url_=ModUpdateManifestUrl;
}
void Updater::pollWorker() {
    if(root_.empty() || GetTickCount64()-lastWorkerPoll_<500) return;
    lastWorkerPoll_=GetTickCount64();
    std::error_code error;
    const auto work=root_/L"FTools-update";
    status_.rollback=std::filesystem::is_regular_file(work/L"rollback"/L"snapshot.json",error);
    if(!process_) return;
    std::array<char,128> buffer{}; DWORD read=0;
    HANDLE stateFile=CreateFileW((work/L"state.txt").c_str(),GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_WRITE|FILE_SHARE_DELETE,
        nullptr,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,nullptr);
    if(stateFile!=INVALID_HANDLE_VALUE) { ReadFile(stateFile,buffer.data(),static_cast<DWORD>(buffer.size()-1),&read,nullptr); CloseHandle(stateFile); }
    std::string value(buffer.data(),read);
    const auto split=value.find('\n'), second=value.find('\n',split==std::string::npos ? 0 : split+1);
    const auto third=value.find('\n',second==std::string::npos ? 0 : second+1);
    const bool own=second!=std::string::npos && third!=std::string::npos && value.substr(second+1,third-second-1)==operation_;
    auto state=own ? value.substr(0,split) : std::string{};
    const std::array<std::pair<const char*,UpdateState>,8> names={{{"Downloading",UpdateState::Downloading},{"Ready",UpdateState::Ready},
        {"RollbackReady",UpdateState::RollbackReady},{"Installing",UpdateState::Installing},{"Installed",UpdateState::Installed},
        {"Restored",UpdateState::Restored},{"Failed",UpdateState::Failed},{"Idle",UpdateState::Idle}}};
    for(auto [name,code]:names) if(state==name) status_.state=code;
    if(WaitForSingleObject(static_cast<HANDLE>(process_),0)==WAIT_OBJECT_0) {
        DWORD exit=1; GetExitCodeProcess(static_cast<HANDLE>(process_),&exit);
        CloseHandle(static_cast<HANDLE>(process_)); process_=nullptr;
        if((exit && status_.state!=UpdateState::Restored) || busy()) { status_.state=UpdateState::Failed; status_.error=UpdateError::Install; }
    }
}
void Updater::startWorker(const wchar_t* mode,UpdateState pending,Language language) {
    if(root_.empty() || busy()) return;
    try {
        const auto work=root_/L"FTools-update";
        const auto attributes=GetFileAttributesW(work.c_str());
        if(attributes!=INVALID_FILE_ATTRIBUTES && (attributes&FILE_ATTRIBUTE_REPARSE_POINT)) throw 1;
        std::filesystem::create_directories(work);
        const auto script=work/L"worker.ps1", temp=work/(L"worker-"+std::to_wstring(GetCurrentProcessId())+L".tmp");
        { std::ofstream out(temp,std::ios::binary|std::ios::trunc); out.write("\xef\xbb\xbf",3); out.write(UpdateWorker,sizeof(UpdateWorker)-1); out.flush(); if(!out) throw 1; }
        if(!MoveFileExW(temp.c_str(),script.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH)) throw 1;
        wchar_t system[MAX_PATH]{}; if(!GetSystemDirectoryW(system,MAX_PATH)) throw 1;
        const auto exe=std::wstring(system)+L"\\WindowsPowerShell\\v1.0\\powershell.exe";
        // PowerShell 7 hosts rewrite PSModulePath. Give this legacy child only
        // its built-in module directory, leaving the host environment untouched.
        std::vector<std::wstring> variables;
        auto* environment=GetEnvironmentStringsW(); if(!environment) throw 1;
        for(auto* entry=environment;*entry;entry+=std::wcslen(entry)+1)
            if(_wcsnicmp(entry,L"PSModulePath=",13)!=0) variables.emplace_back(entry);
        FreeEnvironmentStringsW(environment);
        variables.emplace_back(L"PSModulePath="+std::wstring(system)+L"\\WindowsPowerShell\\v1.0\\Modules");
        std::sort(variables.begin(),variables.end(),[](const auto& a,const auto& b){return _wcsicmp(a.c_str(),b.c_str())<0;});
        std::wstring childEnvironment;
        for(const auto& variable:variables) {childEnvironment+=variable;childEnvironment+=L'\0';}
        childEnvironment+=L'\0';
        FILETIME born{},ended{},kernel{},user{}; if(!GetProcessTimes(GetCurrentProcess(),&born,&ended,&kernel,&user)) throw 1;
        ULARGE_INTEGER created{}; created.LowPart=born.dwLowDateTime; created.HighPart=born.dwHighDateTime;
        operation_=std::to_string(GetCurrentProcessId())+"-"+std::to_string(GetTickCount64());
        const auto& release=status_.release;
        auto command=L"& "+literal(script.wstring())+L" -Mode "+mode+L" -Root "+literal(root_.wstring())+
            L" -Version "+literal(wide(release.version))+L" -CurrentVersion "+literal(wide(Version))+L" -Bytes "+std::to_wstring(release.bytes)+L" -Sha256 "+literal(wide(release.sha256))+
            L" -OwnerId "+std::to_wstring(GetCurrentProcessId())+L" -OwnerStart "+std::to_wstring(created.QuadPart)+
            L" -Operation "+literal(wide(operation_))+
            L" -InstalledMessage "+literal(wide(tr(language,Text::UpdateCompletedNotice)))+
            L" -RestoredMessage "+literal(wide(tr(language,Text::UpdateRestoredNotice)))+
            L" -FailureMessage "+literal(wide(tr(language,Text::UpdateInstallError)))+(quiet_ ? L" -Quiet" : L"");
        auto args=L"\""+exe+L"\" -NoLogo -NoProfile -NonInteractive -ExecutionPolicy Bypass -EncodedCommand "+encoded(command);
        STARTUPINFOW info{}; info.cb=sizeof info; info.dwFlags=STARTF_USESHOWWINDOW; info.wShowWindow=SW_HIDE;
        PROCESS_INFORMATION process{};
        if(!CreateProcessW(exe.c_str(),args.data(),nullptr,nullptr,FALSE,CREATE_NO_WINDOW|CREATE_UNICODE_ENVIRONMENT,childEnvironment.data(),root_.c_str(),&info,&process)) throw 1;
        CloseHandle(process.hThread); process_=process.hProcess; status_.state=pending; status_.error=UpdateError::None;
        lastWorkerPoll_=GetTickCount64();
    } catch(...) { status_.state=UpdateState::Failed; status_.error=UpdateError::Install; }
}
void Updater::install(Language language) {
    if(status_.state==UpdateState::Available && status_.release.archive==updateArchiveUrl(status_.release.version))
        startWorker(L"Install",UpdateState::Downloading,language);
}
void Updater::rollback(Language language) {
    if(status_.rollback) startWorker(L"Rollback",UpdateState::RollbackReady,language);
}
}
