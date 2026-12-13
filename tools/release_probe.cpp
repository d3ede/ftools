#include "updater.hpp"
#include <fstream>
#include <iostream>
#include <iterator>
int main(int argc,char** argv) {
    std::string body;
    if(argc==2) {
        if(std::filesystem::file_size(argv[1])>ftools::UpdateManifestLimit) return 1;
        std::ifstream file(argv[1],std::ios::binary);
        if(!file) return 1;
        body.assign(std::istreambuf_iterator<char>(file),{});
    } else if(argc==1) {
        std::atomic_bool cancel=false;
        auto response=ftools::fetchUpdateManifest(ftools::ModUpdateManifestUrl,cancel);
        if(response.error!=ftools::UpdateError::None) { std::cerr<<"Release channel request failed: "<<int(response.error)<<'\n'; return 2; }
        body=std::move(response.body);
    } else return 3;
    auto manifest=ftools::parseUpdateManifest(body);
    if(!manifest || manifest->archive!=ftools::updateArchiveUrl(manifest->version)) return 4;
    std::cout<<manifest->version<<'\n'<<manifest->bytes<<'\n'<<manifest->sha256<<'\n'<<manifest->archive<<'\n';
}
