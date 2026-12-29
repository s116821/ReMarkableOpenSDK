// Owned profile-shape controls only. None of these tables can issue Admission.
#include "admission.h"
#include "profile.h"
#include <cassert>
#include <cstdio>
#include <iterator>
#include <type_traits>
#include <utility>
#ifdef NDEBUG
#error Admission fixture assertions must remain enabled.
#endif
using namespace remarkable::rm1_observation;
using namespace remarkable::rm1_observation::detail;
static_assert(!std::is_default_constructible_v<Admission>);
static_assert(!std::is_copy_constructible_v<Admission>);
static_assert(!std::is_copy_assignable_v<Admission>);
static_assert(!std::is_destructible_v<Admission>);

void weakProviderProfiles(Profile p) {
    // Keep all eight ordinary roles present, so a wrong role cannot fail just
    // because a required provider disappeared. The three files use distinct indices.
    std::array<SymbolPin,9> symbols{};
    assert(p.symbolCount+1==symbols.size());
    for(std::size_t i=0;i<p.symbolCount;++i)symbols[i]=p.symbols[i];
    p.symbols=symbols.data();p.symbolCount=symbols.size();
    BindingSite sites[]={{Consumer::Adapter,0x600,8,3,22},{Consumer::Main,0x600,9,4,22},
                         {Consumer::Main,0x604,10,4,22}};
    auto &pin=symbols.back();pin=symbols[0];pin.binding=2;pin.versionIndex=7;pin.sites=sites;
    const auto accept=[&](ProviderRole role,const char *version,const char *name) {
        pin.provider=role;pin.version=version;pin.name=name;
        pin.siteCount=1;assert(complete(p));
        pin.siteCount=2;assert(complete(p));
    };
    // Independently enumerate the selected 6.0.112 names and versions.
    static_assert(std::size(weakFunctions)==24);
    for(const auto *name:{"_Exit","bind","chmod","close","dl_iterate_phdr","ferror","fgets",
                          "fopen64","geteuid","getpid","getppid","listen","open64","openat64",
                          "pread64","socket","sysconf","unsetenv","write"})
        accept(ProviderRole::Libc,"GLIBC_2.4",name);
    for(const auto *name:{"_ZNSt7__cxx1112basic_stringIcSt11char_traitsIcESaIcEE10_M_disposeEv",
                          "_ZNSt7__cxx1112basic_stringIcSt11char_traitsIcESaIcEE9_M_assignERKS4_",
                          "_ZNSt7__cxx1112basic_stringIcSt11char_traitsIcESaIcEE9_M_createERjj"})
        accept(ProviderRole::Cxx,"GLIBCXX_3.4.21",name);
    accept(ProviderRole::Libc,"GLIBC_2.34","__getsockopt64");
    accept(ProviderRole::Libc,"GLIBC_2.25","getrandom");
    for(int fault=0;fault<19;++fault) {
        const auto saved=pin;const auto first=sites[0];const auto second=sites[1];
        if(fault==0)pin.provider=ProviderRole::Cxx;
        if(fault==1)pin.version="GLIBC_2.4";
        if(fault==2)pin.name="getrandom_extra";
        if(fault==3){pin.provider=ProviderRole::Gcc;pin.name="__aeabi_unwind_cpp_pr1";pin.version="GCC_3.5";}
        if(fault==4)pin.kind=SymbolKind::Object;
        if(fault==5)pin.visibility=2;
        if(fault==6)pin.versionIndex|=0x8000;
        if(fault==7)pin.alignment=4;
        if(fault==8)pin.writable=true;
        if(fault==9)pin.size=0;
        if(fault==10){pin.sites=sites+1;pin.siteCount=1;} // Main alone.
        if(fault==11){sites[1].consumer=Consumer::Adapter;sites[1].offset+=4;}
        if(fault==12)pin.siteCount=3; // Two distinct Main slots.
        if(fault==13)sites[0].versionIndex|=0x8000;
        if(fault==14)sites[1].relocation=21;
        if(fault==15)sites[0].relocation=2;
        if(fault==16)sites[0].addend=4;
        if(fault==17)sites[0].offset=p.selfSymbols[0].sites[0].offset;
        if(fault==18)sites[0].offset=p.optionalCrt[0].sites[0].offset;
        assert(!complete(p));pin=saved;sites[0]=first;sites[1]=second;
    }
    // A global pin for a different version cannot alias the selected name in either order.
    symbols[0].name=pin.name;assert(!complete(p));
    std::swap(symbols[0],pin);assert(!complete(p));
    std::puts("PASS 24 weak provider functions, exact versions and adapter/main slot constraints");
}

int main() {
    assert(reviewedProfile()==nullptr);
    const char *hash="1111111111111111111111111111111111111111111111111111111111111111";
    const std::array<const char*,8> names{{"core","qml","quick","gui","network","libc","cxx","gcc"}};
    std::array<SymbolPin,8> symbols;
    std::array<BindingSite,8> sites;
    for(std::size_t i=0;i<symbols.size();++i) {
        sites[i]={Consumer::Adapter,std::uint32_t(4+i*4),1,2,22};
        auto &s=symbols[i];s.name=names[i];s.version="fixture-only";s.provider=ProviderRole(i);
        s.value=4;s.size=4;s.dynsymIndex=1;s.versionIndex=2;s.sites=&sites[i];s.siteCount=1;
    }
    Profile p;p.manifestSha256=hash;p.executableSha256=hash;p.qtVersion="fixture-only";p.executableBytes=128;
    for(auto &pin:p.providers)pin={hash,128};
    p.symbols=symbols.data();p.symbolCount=symbols.size();
    assert(complete(p)); // Schema mechanics, NOT runtime/provider compatibility.
    for(std::size_t i=0;i<p.providers.size();++i){auto broken=p;broken.providers[i]={};assert(!complete(broken));}
    for(std::size_t i=0;i<symbols.size();++i){p.symbolCount=i;assert(!complete(p));}
    p.symbolCount=symbols.size();
    for(int fault=0;fault<10;++fault){
        auto broken=p;
        if(fault==0)broken.manifestSha256=nullptr;
        if(fault==1)broken.executableSha256="0000000000000000000000000000000000000000000000000000000000000000";
        if(fault==2)broken.executableSha256="FFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFF";
        if(fault==3)broken.qtVersion="";
        if(fault==4)broken.executableBytes=0;
        if(fault==5)broken.executableBytes=64*1024*1024+1;
        if(fault==6)broken.symbolCount=4097;
        if(fault==7)broken.symbols=nullptr;
        if(fault==8)broken.providers[0].bytes=0;
        if(fault==9)broken.providers[0].bytes=64*1024*1024+1;
        assert(!complete(broken));
    }
    for(int fault=0;fault<16;++fault){
        const auto saved=symbols[0];
        if(fault==0)symbols[0].name="";
        if(fault==1)symbols[0].name=symbols[1].name;
        if(fault==2)symbols[0].version="";
        if(fault==3)symbols[0].provider=ProviderRole::Count;
        if(fault==4)symbols[0].value=0;
        if(fault==5)symbols[0].size=0;
        if(fault==6)symbols[0].siteCount=0;
        if(fault==7)symbols[0].dynsymIndex=0;
        if(fault==8)symbols[0].versionIndex=1;
        if(fault==9)symbols[0].kind=SymbolKind(99);
        if(fault==10)symbols[0].binding=2;
        if(fault==11)symbols[0].visibility=2;
        if(fault==12)symbols[0].alignment=3;
        if(fault==13)symbols[0].sites=nullptr;
        if(fault==14)symbols[0].siteCount=257;
        if(fault==15)symbols[0].kind=SymbolKind::Object;
        assert(!complete(p));symbols[0]=saved;
    }
    for(int fault=0;fault<7;++fault) {
        const auto saved=sites[0];
        if(fault==0)sites[0].consumer=Consumer::Count;
        if(fault==1)sites[0].offset=3;
        if(fault==2)sites[0].offset=sites[1].offset;
        if(fault==3)sites[0].dynsymIndex=0;
        if(fault==4)sites[0].versionIndex=1;
        if(fault==5)sites[0].relocation=20; // COPY cannot be selected by schema.
        if(fault==6){sites[0].relocation=2;sites[0].addend=1;} // Function interior remains refused.
        assert(!complete(p));sites[0]=saved;
    }
    sites[0].relocation=2;assert(complete(p));sites[0].relocation=22;
    BindingSite selfSites[]={{Consumer::Adapter,0x100,2,1,2,0},{Consumer::Adapter,0x104,2,1,21,0}};
    ArtifactSelfPin self;self.name="owned-self-fixture";self.value=0x200;self.size=16;self.dynsymIndex=2;
    self.kind=SymbolKind::Object;self.alignment=4;self.sites=selfSites;self.siteCount=2;
    p.selfSymbols=&self;p.selfSymbolCount=1;assert(complete(p));
    for(int fault=0;fault<12;++fault) {
        const auto saved=self;const auto first=selfSites[0];
        if(fault==0)self.binding=1;
        if(fault==1)self.visibility=2;
        if(fault==2)self.versionIndex=2;
        if(fault==3)self.name=symbols[0].name;
        if(fault==4)selfSites[0].offset=sites[0].offset;
        if(fault==5)selfSites[0].consumer=Consumer::Main;
        if(fault==6)selfSites[0].addend=8;
        if(fault==7)selfSites[0].versionIndex=2;
        if(fault==8)selfSites[0].relocation=20;
        if(fault==9)self.sites=nullptr;
        if(fault==10)self.siteCount=0;
        if(fault==11)selfSites[0].offset=selfSites[1].offset;
        assert(!complete(p));self=saved;selfSites[0]=first;
    }
    BindingSite crtSites[]={{Consumer::Adapter,0x300,3,1,21,0},{Consumer::Adapter,0x304,4,1,21,0},
        {Consumer::Adapter,0x308,5,1,21,0},{Consumer::Adapter,0x30c,5,1,22,0}};
    OptionalCrtNull crt[]={{"_ITM_registerTMCloneTable",3,crtSites,1},
        {"_ITM_deregisterTMCloneTable",4,crtSites+1,1},{"__gmon_start__",5,crtSites+2,2}};
    p.optionalCrt=crt;p.optionalCrtCount=3;assert(complete(p));
    for(unsigned fault=0;fault<15;++fault) {
        const auto saved=crt[0];const auto site=crtSites[0];const auto symbol=symbols[0];const auto own=self;
        if(fault==0)crt[0].name="another_optional_symbol";
        if(fault==1)crt[0].name=crt[1].name;
        if(fault==2)crtSites[0].offset=crtSites[1].offset;
        if(fault==3)crtSites[0].offset=sites[0].offset;
        if(fault==4)crtSites[0].offset=selfSites[0].offset;
        if(fault==5)crtSites[0].consumer=Consumer::Main;
        if(fault==6)crtSites[0].relocation=22;
        if(fault==7)crtSites[0].versionIndex=2;
        if(fault==8)crt[0].siteCount=0;
        if(fault==9)crt[0].dynsymIndex=0;
        if(fault==10)crtSites[0].dynsymIndex=99;
        if(fault==11)crtSites[0].addend=4;
        if(fault==12)symbols[0].name=crt[0].name;
        if(fault==13)self.name=crt[0].name;
        if(fault==14)crt[0].sites=nullptr;
        assert(!complete(p));crt[0]=saved;crtSites[0]=site;symbols[0]=symbol;self=own;
    }
    p.optionalCrtCount=2;assert(!complete(p));p.optionalCrtCount=3;
    // Existing four-field initializers must still require the old encoding.
    for(const auto &pin:crt)assert(pin.versionIndex==1);
    const auto setCrtVersion=[&](std::uint16_t raw) {
        for(auto &pin:crt)pin.versionIndex=raw;
        for(auto &site:crtSites)site.versionIndex=raw;
    };
    for(const auto raw:{1u,0u}) {
        setCrtVersion(raw);assert(complete(p));
        for(auto &site:crtSites) {
            site.versionIndex^=1;assert(!complete(p));site.versionIndex^=1;
            site.versionIndex^=0x8000;assert(!complete(p));site.versionIndex^=0x8000;
        }
        for(auto &pin:crt) {
            pin.versionIndex^=1;
            assert(!optionalCrtShape(pin));
            // The individual pin is coherent again, but the set is mixed.
            for(auto &site:crtSites)if(site.dynsymIndex==pin.dynsymIndex)site.versionIndex^=1;
            assert(optionalCrtShape(pin));assert(!complete(p));
            setCrtVersion(raw);
        }
    }
    for(const auto raw:{2u,0x8000u,0x8001u}) {
        setCrtVersion(raw);
        for(const auto &pin:crt)assert(!optionalCrtShape(pin));
        assert(!complete(p));
    }
    // Explicit zero belongs only to optional imports, never providers or self.
    setCrtVersion(0);assert(complete(p));
    symbols[0].versionIndex=0;assert(!complete(p));symbols[0].versionIndex=2;
    sites[0].versionIndex=0;assert(!complete(p));sites[0].versionIndex=2;
    self.versionIndex=0;assert(!complete(p));
    for(auto &site:selfSites)site.versionIndex=0;
    assert(!complete(p));
    self.versionIndex=1;assert(!complete(p));
    for(auto &site:selfSites)site.versionIndex=1;
    assert(complete(p));
    weakProviderProfiles(p);
    assert(reviewedProfile()==nullptr);
    std::puts("PASS sealed admission traits and incomplete-profile controls; no RM1 admission or target facts");
    std::puts("PASS optional CRT versions 1 and 0, mixed set and independent provider/self refusals");
}
