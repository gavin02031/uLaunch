#include <ul/glassnx/FileBrowser.hpp>
#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <unistd.h>
int main(){
    using namespace ul::glassnx;
    assert(ValidSdPath("sdmc:/"));
    assert(JoinSdPath("sdmc:/","switch")=="sdmc:/switch");
    assert(JoinSdPath("sdmc:/switch","logs")=="sdmc:/switch/logs");
    assert(ParentSdPath("sdmc:/switch/logs")=="sdmc:/switch");
    assert(ParentSdPath("sdmc:/switch")=="sdmc:/");
    assert(ParentSdPath("sdmc:/")=="sdmc:/");
    for(const auto *s:{"..",".","a/b","a\\b","other:",""})assert(JoinSdPath("sdmc:/",s).empty());
    for(const auto *s:{"sdmc:/../switch","sdmc:/switch/","sdmc://switch","bis:/","sdmc:/foo:bar"})assert(!ValidSdPath(s));
    char temp[]="/tmp/glassnx-files-XXXXXX";assert(mkdtemp(temp));
    const std::string root=temp,folder=root+"/z-folder",file=root+"/a-file",link=root+"/link";
    assert(mkdir(folder.c_str(),0700)==0);
    auto *fp=fopen(file.c_str(),"wb");assert(fp);fputs("test",fp);assert(fclose(fp)==0);
    assert(symlink(folder.c_str(),link.c_str())==0);
    auto scan=ScanDirectory(root);assert(!scan.error&&!scan.truncated&&scan.entries.size()==3);
    assert(scan.entries[0].directory&&scan.entries[0].name=="z-folder");
    assert(scan.entries[1].regular&&scan.entries[1].name=="a-file");
    assert(!scan.entries[2].directory&&!scan.entries[2].regular);
    assert(ScanDirectory(root+"/missing").error);
    unlink(link.c_str());unlink(file.c_str());rmdir(folder.c_str());rmdir(root.c_str());
    puts("GlassNX Files checks passed");
}
