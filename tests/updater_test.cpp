#include "updater.hpp"
#include "settings.hpp"
#include "version.hpp"
#include <cassert>
#include <chrono>
#include <fstream>
#include <iostream>
#include <semaphore>
using namespace ftools;
namespace {
std::string manifest(std::string version="t2") {
    return "schema=1\nversion="+version+"\narchive="+updateArchiveUrl(version)+"\nbytes=1024\nsha256="+
        std::string(64,'a')+"\nnotes.en=Update notes\nnotes.ru=Описание обновления\n";
}
void finish(Updater& updater) {
    auto deadline=std::chrono::steady_clock::now()+std::chrono::seconds(5);
    while(updater.status().state==UpdateState::Checking && std::chrono::steady_clock::now()<deadline) {
        updater.poll(); std::this_thread::yield();
    }
    assert(updater.status().state!=UpdateState::Checking);
}
}
int main(int argc,char** argv) {
    assert(argc==2);
    {
        Updater updater("https://releases.example/manifest",[](auto,const auto&){return UpdateResponse{UpdateError::None,manifest("t4294967295")};});
        const auto root=std::filesystem::absolute(std::filesystem::path(argv[1])/"mods");
        updater.enableInstallation(root,true);
        assert(updater.status().modLayout && !updater.status().canInstall && !updater.status().rollback);
        updater.check(); finish(updater);
        assert(updater.status().state==UpdateState::Available && updater.status().modLayout && !updater.status().canInstall);
        updater.install(Language::Russian); updater.rollback(Language::English); updater.poll();
        assert(updater.status().state==UpdateState::Available && !std::filesystem::exists(root/"FTools-update"));
    }
    assert(updateVersion("t1")==1 && updateVersion("t10")==10 && updateVersion("t4294967295")==UINT32_MAX);
    assert(*updateVersion("t10")>*updateVersion("t2"));
    for(auto version:{"", "t", "t0", "t01", "T1", "t-1", "t1.1", "t2a", "t4294967296", "t1 "}) assert(!updateVersion(version));
    assert(updateHttpsUrl("https://releases.example/a%20b.zip?download=1"));
    assert(updateDownloadUrl(UpdateManifestUrl));
    assert(updateDownloadUrl(ModUpdateManifestUrl));
    {
        unsigned requests=0;
        Updater updater(std::string(UpdateManifestUrl),[&](std::string_view url,const auto&) {
            assert(url==ModUpdateManifestUrl); ++requests;
            return UpdateResponse{UpdateError::None,manifest(std::string(Version))};
        });
        updater.enableInstallation(std::filesystem::absolute(std::filesystem::path(argv[1])/"MODS"),true);
        updater.check(); finish(updater);
        assert(requests==1 && updater.status().state==UpdateState::Current && !updater.status().canInstall);
    }
    assert(updateDownloadUrl("https://release-assets.githubusercontent.com/github-production-release-asset/123/abc?token=1"));
    for(auto url:{"https://evil.example/a","https://github.com/other/repo/releases/a", "https://github.com.evil/d3ede/ftools/releases/a",
        "http://release-assets.githubusercontent.com/a", "https://release-assets.githubusercontent.com.evil/a"}) assert(!updateDownloadUrl(url));
    for(auto url:{"http://example/a","https:///a","https://example", "https://a@b/a", "https://example:80/a",
        "https://example/a#b","https://example\\evil/a","https://example/\n"}) assert(!updateHttpsUrl(url));
    const auto valid=manifest(); auto parsed=parseUpdateManifest(valid);
    assert(parsed && parsed->version=="t2" && parsed->bytes==1024 && parsed->notesRu=="Описание обновления");
    assert(parseUpdateManifest("\xef\xbb\xbf"+valid));
    auto crlf=valid; for(size_t at=0;(at=crlf.find('\n',at))!=std::string::npos;at+=2) crlf.insert(at,"\r");
    assert(parseUpdateManifest(crlf));
    auto badField=[&](std::string_view field,std::string replacement) {
        auto invalid=valid; const auto begin=invalid.find(field); assert(begin!=std::string::npos);
        invalid.replace(begin,invalid.find('\n',begin)-begin,std::move(replacement));
        assert(!parseUpdateManifest(invalid));
    };
    badField("schema=","schema=2"); badField("version=","version=t01");
    badField("archive=","archive=file:///FTools.zip"); badField("bytes=","bytes=67108865");
    badField("bytes=","bytes=511"); badField("bytes=","bytes=18446744073709551616");
    badField("sha256=","sha256="+std::string(64,'g')); badField("notes.en=","notes.en=");
    badField("notes.ru=","notes.ru="+std::string(4097,'x'));
    assert(!parseUpdateManifest(valid+"schema=1\n"));
    assert(!parseUpdateManifest(valid+"command=run\n"));
    assert(!parseUpdateManifest(valid.substr(0,valid.find("notes.ru="))));
    assert(!parseUpdateManifest(std::string(UpdateManifestLimit+1,'x')));
    for(auto malformed:{std::string("\0",1),std::string("\xc0\xaf"),std::string("\xed\xa0\x80"),std::string("\xf4\x90\x80\x80")})
        assert(!parseUpdateManifest(valid+malformed));
    const auto currentVersion=updateVersion(Version);
    assert(currentVersion && *currentVersion<UINT32_MAX);
    const auto nextVersion="t"+std::to_string(*currentVersion+1);
    std::atomic_int calls=0;
    auto fetch=[&](std::string_view,const std::atomic_bool&){++calls; return UpdateResponse{UpdateError::None,manifest(nextVersion)};};
    { Updater empty("",fetch); empty.menuOpened(true,false); empty.check(); assert(calls==0 && empty.status().state==UpdateState::Unconfigured); }
    { Updater invalid("http://example/manifest",fetch); invalid.check(); assert(calls==0 && invalid.status().state==UpdateState::Failed); }
    {
        Updater updater("https://releases.example/manifest",fetch);
        updater.menuOpened(false,false); updater.menuOpened(true,true); assert(calls==0);
        updater.menuOpened(true,false); finish(updater); assert(calls==1 && updater.status().state==UpdateState::Available);
        assert(updater.status().release.version==nextVersion);
        updater.menuOpened(true,false); finish(updater); assert(calls==1);
        updater.check(); finish(updater); assert(calls==2);
    }
    for(const auto& releaseVersion:{std::string(Version),std::string("t1")}) {
        std::binary_semaphore entered(0), release(0);
        Updater updater("https://releases.example/manifest",[&](auto,const auto&){entered.release(); release.acquire(); return UpdateResponse{UpdateError::None,manifest(releaseVersion)};});
        updater.check(); entered.acquire(); updater.check(); updater.poll();
        assert(updater.status().state==UpdateState::Checking); release.release(); finish(updater);
        assert(updater.status().state==UpdateState::Current);
    }
    for(auto error:{UpdateError::Network,UpdateError::Response,UpdateError::Manifest}) {
        Updater updater("https://releases.example/manifest",[=](auto,const auto&){return UpdateResponse{error,{}};});
        updater.check(); finish(updater); assert(updater.status().state==UpdateState::Failed && updater.status().error==error);
        assert(updater.status().release.version.empty());
    }
    {
        int attempt=0;
        Updater updater("https://releases.example/manifest",[&](auto,const auto&){return UpdateResponse{UpdateError::None,attempt++ ? manifest(nextVersion) : "corrupt"};});
        updater.check(); finish(updater); assert(updater.status().error==UpdateError::Manifest);
        updater.check(); finish(updater); assert(updater.status().state==UpdateState::Available && updater.status().error==UpdateError::None);
    }
    {
        auto other=manifest(); other.replace(other.find("https://github.com"),other.find("\nbytes=")-other.find("https://github.com"),"https://evil.example/FTools.zip");
        Updater updater("https://releases.example/manifest",[&](auto,const auto&){return UpdateResponse{UpdateError::None,other};});
        updater.check(); finish(updater); assert(updater.status().error==UpdateError::Manifest);
    }
    {
        std::atomic_bool stopped=false;
        { Updater updater("https://releases.example/manifest",[&](auto,const std::atomic_bool& cancelled){while(!cancelled) std::this_thread::yield(); stopped=true; return UpdateResponse{};}); updater.check(); }
        assert(stopped);
    }
    const auto path=std::filesystem::path(argv[1])/"settings.ini";
    Settings settings; assert(!settings.automaticUpdates);
    settings.automaticUpdates=true; settings.language=Language::Russian; settings.damage.x=.72f;
    assert(saveSettings(path,settings)); const auto loaded=loadSettings(path);
    assert(loaded.automaticUpdates && loaded.language==Language::Russian && loaded.damage.x==.72f);
    { std::ofstream out(path); out<<"language=ru\nautomaticUpdates=invalid\n"; }
    assert(!loadSettings(path).automaticUpdates && loadSettings(path).language==Language::Russian);
    std::cout<<"Update metadata, version ordering, asynchronous checks, retries, cancellation and preferences passed\n";
}
