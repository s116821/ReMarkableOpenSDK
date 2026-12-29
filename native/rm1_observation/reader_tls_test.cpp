// Host-only ELF32 data and address arithmetic. No code is mapped or executed.
#include "bindings.h"
#include <cassert>
#include <cstddef>
#include <cstdio>
#include <cstdlib>

#ifdef NDEBUG
#error Reader TLS fixture assertions must remain enabled.
#endif

using namespace remarkable::rm1_observation::detail;
namespace {
using Word=std::uint32_t;
constexpr const char *names[]={
    "_ZN10remarkable14rm2_3_28_0_17214capture_detail7runningE",
    "_ZN10remarkable14rm2_3_28_0_17214capture_detail9reenteredE",
    "_ZN15reader_selected6detail5entryE",
    "_ZN23reader_identity_capture6detail7runningE",
    "_ZN23reader_identity_capture6detail9reenteredE",
    "_ZN27reader_insertion_post_order6detail7readingE",
    "_ZN27reader_insertion_post_order6detail9reenteredE"
};
// Symbol, relocation and byte order are deliberately different.
constexpr std::array<Word,7> offsets{7,6,4,3,2,1,0};
constexpr std::array<Word,7> slots{6,2,3,1,0,4,5};
enum Section : Elf32_Half { Dynstr=1,Dynsym,Versions,Rel,Tbss,Dynamic,Got,Strings,Symbols,Spare };
enum Segment { Load,Table,Tls,Relro,Extra };

struct Fixture {
    Elf32_Ehdr header{};
    Elf32_Phdr ph[5]{};
    Elf32_Shdr sh[11]{};
    char dynstr[96]="\0ordinary";
    Elf32_Sym dynsym[2]{};
    Elf32_Half versions[2]{0,1};
    Elf32_Rel rel[8]{};
    Elf32_Word storage[2]{};
    Elf32_Dyn dynamic[11]{};
    Elf32_Word got[8]{};
    char strings[640]{};
    Elf32_Sym symbols[10]{};

    Fixture() {
        std::memcpy(header.e_ident,ELFMAG,SELFMAG);
        header.e_ident[EI_CLASS]=ELFCLASS32;header.e_ident[EI_DATA]=ELFDATA2LSB;
        header.e_ident[EI_VERSION]=header.e_version=EV_CURRENT;header.e_flags=0x05000400;
        header.e_type=ET_DYN;header.e_machine=EM_ARM;header.e_ehsize=sizeof header;
        header.e_phoff=offsetof(Fixture,ph);header.e_phentsize=sizeof ph[0];header.e_phnum=5;
        header.e_shoff=offsetof(Fixture,sh);header.e_shentsize=sizeof sh[0];header.e_shnum=11;
        header.e_shstrndx=Strings;
        constexpr Word base=0x1000,limit=offsetof(Fixture,strings);
        constexpr Word dyn=offsetof(Fixture,dynamic),tls=offsetof(Fixture,storage);
        ph[Load]={PT_LOAD,0,base,base,limit,limit,PF_R|PF_W,0x1000};
        ph[Table]={PT_DYNAMIC,dyn,base+dyn,base+dyn,sizeof dynamic,sizeof dynamic,PF_R|PF_W,4};
        ph[Tls]={PT_TLS,tls,base+tls,base+tls,0,8,PF_R,4};
        ph[Relro]={PT_GNU_RELRO,tls,base+tls,base+tls,limit-tls,limit-tls,PF_R,1};
        Word used=1;
        const auto intern=[&](const char *s){
            const auto at=used;
            used+=std::strlen(s)+1;
            assert(used<=sizeof strings);
            std::strcpy(strings+at,s);
            return at;
        };
        const auto section=[&](Section i,const char *name,Word type,Word flags,Word at,
                               Word size,Word align,Word link=0,Word stride=0) {
            sh[i]={intern(name),type,flags,(flags&SHF_ALLOC)?base+at:0,at,size,link,0,align,stride};
        };
        constexpr Word rw=SHF_WRITE|SHF_ALLOC;
        section(Dynstr,".dynstr",SHT_STRTAB,SHF_ALLOC,offsetof(Fixture,dynstr),sizeof dynstr,1);
        section(Dynsym,".dynsym",SHT_DYNSYM,SHF_ALLOC,offsetof(Fixture,dynsym),sizeof dynsym,4,Dynstr,sizeof dynsym[0]);
        section(Versions,".gnu.version",SHT_GNU_versym,SHF_ALLOC,offsetof(Fixture,versions),sizeof versions,2,Dynsym,sizeof versions[0]);
        section(Rel,".rel.dyn",SHT_REL,SHF_ALLOC,offsetof(Fixture,rel),sizeof rel,4,Dynsym,sizeof rel[0]);
        section(Tbss,".tbss",SHT_NOBITS,rw|SHF_TLS,tls,8,4);
        section(Dynamic,".dynamic",SHT_DYNAMIC,rw,dyn,sizeof dynamic,4,Dynstr,sizeof dynamic[0]);
        section(Got,".got",SHT_PROGBITS,rw,offsetof(Fixture,got),sizeof got,4);
        section(Strings,".strtab",SHT_STRTAB,0,offsetof(Fixture,strings),sizeof strings,1);
        section(Symbols,".symtab",SHT_SYMTAB,0,offsetof(Fixture,symbols),sizeof symbols,4,Strings,sizeof symbols[0]);
        sh[Dynsym].sh_info=1;sh[Symbols].sh_info=10;
        dynsym[1]={1,0,0,ELF32_ST_INFO(STB_GLOBAL,STT_FUNC),STV_DEFAULT,SHN_UNDEF};
        const auto local=[&](const char *name,Word at,Word size){
            return Elf32_Sym{intern(name),at,size,ELF32_ST_INFO(STB_LOCAL,STT_TLS),STV_DEFAULT,Tbss};
        };
        for(unsigned i=0;i<7;++i) {
            symbols[i+1]=local(names[i],offsets[i],i==2?2:1);
            got[slots[i]]=offsets[i];
            rel[i]={sh[Got].sh_addr+4*i,ELF32_R_INFO(0,R_ARM_TLS_TPOFF32)};
        }
        symbols[8]=local("$d",0,0);symbols[9]=local("_TLS_MODULE_BASE_",0,0);
        // An unrelated ordinary relocation may coexist but cannot overlap a slot.
        rel[7]={sh[Got].sh_addr+28,ELF32_R_INFO(0,R_ARM_RELATIVE)};
        unsigned n=0;
        const auto tag=[&](Elf32_Sword key,Word value){dynamic[n++]={key,{value}};};
        tag(DT_STRTAB,sh[Dynstr].sh_addr);tag(DT_STRSZ,sizeof dynstr);
        tag(DT_SYMTAB,sh[Dynsym].sh_addr);tag(DT_SYMENT,sizeof dynsym[0]);tag(DT_VERSYM,sh[Versions].sh_addr);
        tag(DT_REL,sh[Rel].sh_addr);tag(DT_RELSZ,sizeof rel);tag(DT_RELENT,sizeof rel[0]);
        tag(DT_FLAGS,DF_STATIC_TLS|DF_BIND_NOW);
    }
    ReaderTls parse()const {
        std::vector<unsigned char> bytes(sizeof *this);
        std::memcpy(bytes.data(),this,sizeof *this);
        return BindingImage(std::move(bytes)).readerTls();
    }
};

void refused(const Fixture &f,const char *change) {
    try { (void)f.parse(); } catch(const BindingError &) { return; }
    std::fprintf(stderr,"unexpected Reader TLS acceptance for %s\n",change);
    std::abort();
}

void metadata() {
    Fixture good;
    const auto parsed=good.parse();
    assert(parsed.offsets==offsets);
    for(unsigned i=0;i<7;++i)assert(parsed.places[i]==good.sh[Got].sh_addr+4*slots[i]);
    std::swap(good.symbols[1],good.symbols[6]);
    std::swap(good.rel[0],good.rel[4]);
    good.sh[Symbols].sh_size-=2*sizeof(Elf32_Sym);
    good.sh[Symbols].sh_info-=2;
    const auto reordered=good.parse();
    assert(reordered.places==parsed.places&&reordered.offsets==parsed.offsets);
    // A different valid linker layout changes the name-to-slot association.
    std::swap(good.symbols[1].st_value,good.symbols[6].st_value);
    auto expected=parsed;
    std::swap(expected.offsets[0],expected.offsets[5]);
    std::swap(expected.places[0],expected.places[5]);
    const auto moved=good.parse();
    assert(moved.offsets==expected.offsets&&moved.places==expected.places);

#define REFUSE(...) do { Fixture f; __VA_ARGS__; refused(f,#__VA_ARGS__); } while(false)
    REFUSE(f.header.e_type=ET_EXEC);
    REFUSE(f.ph[Tls].p_type=PT_NULL);
    REFUSE(f.ph[Extra]=f.ph[Tls]);
    REFUSE(f.ph[Tls].p_flags|=PF_W);
    REFUSE(f.ph[Tls].p_filesz=1);
    REFUSE(f.ph[Tls].p_memsz=9);
    REFUSE(f.ph[Tls].p_align=8);
    REFUSE(f.ph[Tls].p_offset+=4);
    REFUSE(f.ph[Tls].p_vaddr+=4);
    REFUSE(f.sh[Spare]=f.sh[Tbss]);
    REFUSE(f.sh[Tbss].sh_offset+=4);
    REFUSE(f.sh[Tbss].sh_addr+=4);
    REFUSE(f.sh[Tbss].sh_flags^=SHF_WRITE);
    REFUSE(f.sh[Tbss].sh_type=SHT_PROGBITS);
    REFUSE(f.sh[Tbss].sh_size=7);
    REFUSE(f.sh[Tbss].sh_addralign=1);
    REFUSE(f.ph[Load].p_flags=PF_R);
    REFUSE(f.ph[Load].p_flags|=PF_X);
    REFUSE(f.sh[Spare]=f.sh[Symbols]);
    REFUSE(f.sh[Symbols].sh_flags=SHF_ALLOC);
    REFUSE(f.sh[Symbols].sh_entsize=1);
    REFUSE(f.sh[Symbols].sh_info=7);
    REFUSE(f.sh[Strings].sh_flags=SHF_ALLOC);
    REFUSE(f.symbols[0].st_size=1);
    REFUSE(f.symbols[1].st_name=f.symbols[2].st_name);
    REFUSE(f.symbols[1].st_shndx=SHN_UNDEF);
    REFUSE(f.symbols[1].st_other=STV_HIDDEN);
    REFUSE(f.symbols[1].st_info=ELF32_ST_INFO(STB_GLOBAL,STT_TLS));
    REFUSE(f.symbols[1].st_info=ELF32_ST_INFO(STB_LOCAL,STT_OBJECT));
    REFUSE(f.symbols[1].st_value=8);
    REFUSE(f.symbols[3].st_size=1);
    REFUSE(f.symbols[2].st_value=5;f.got[slots[1]]=5);
    REFUSE(f.symbols[8].st_size=1);
    REFUSE(f.strings[f.symbols[8].st_name]='x');
    REFUSE(f.symbols[9]=f.symbols[1]);
    REFUSE(f.symbols[9].st_value=1);
    REFUSE(std::strcpy(f.dynstr+1,names[0]));
    REFUSE(f.dynsym[1].st_info=ELF32_ST_INFO(STB_GLOBAL,STT_TLS));
    REFUSE(f.dynamic[8].d_un.d_val=DF_BIND_NOW);
    REFUSE(f.dynamic[8].d_un.d_val=DF_STATIC_TLS);
    REFUSE(f.dynamic[9]=f.dynamic[8]);
    for(const auto tag:{DT_RELR,DT_RELRSZ,DT_RELRENT})
        REFUSE(f.dynamic[9]={tag,{4}});
    REFUSE(f.sh[Spare].sh_type=SHT_RELR;f.sh[Spare].sh_size=4);
    REFUSE(f.dynamic[9]={DT_RELCOUNT,{1}});
    REFUSE(f.dynamic[9]={DT_RELCOUNT,{9}});
    REFUSE(f.sh[Rel].sh_info=Got);
    Fixture prefixed;
    std::swap(prefixed.rel[0],prefixed.rel[7]);
    prefixed.dynamic[9]={DT_RELCOUNT,{1}};
    assert(prefixed.parse().places==parsed.places);
    REFUSE(f.dynamic[5].d_tag=DT_JMPREL;f.dynamic[6].d_tag=DT_PLTRELSZ;
           f.dynamic[7]={DT_PLTREL,{DT_REL}});
    REFUSE(f.rel[1].r_info=ELF32_R_INFO(1,R_ARM_TLS_TPOFF32));
    REFUSE(f.rel[1].r_info=ELF32_R_INFO(0,R_ARM_RELATIVE));
    REFUSE(f.rel[7].r_info=ELF32_R_INFO(0,R_ARM_TLS_TPOFF32));
    for(const auto type:{R_ARM_TLS_DTPMOD32,R_ARM_TLS_DTPOFF32,R_ARM_TLS_DESC,R_ARM_TLS_IE32,R_ARM_TLS_GD32})
        REFUSE(f.rel[7].r_info=ELF32_R_INFO(0,type));
    REFUSE(f.rel[1].r_offset=f.rel[0].r_offset);
    REFUSE(f.rel[7].r_offset=f.rel[1].r_offset);
    REFUSE(f.rel[7].r_offset=f.rel[6].r_offset+1);
    REFUSE(f.rel[0].r_offset+=1);
    REFUSE(f.got[0]=f.got[1]);
    REFUSE(f.got[0]=5);
    REFUSE(f.ph[Extra]=f.ph[Relro]);
    REFUSE(f.ph[Relro].p_offset+=4);
    REFUSE(f.ph[Relro].p_memsz-=5;f.ph[Relro].p_filesz-=5);
    REFUSE(f.sh[Spare]=f.sh[Got]);
    REFUSE(f.sh[Got].sh_size-=5);
    REFUSE(f.sh[Got].sh_type=SHT_NOBITS);
    REFUSE(f.sh[Got].sh_flags^=SHF_WRITE);
    REFUSE(f.sh[Got].sh_flags|=SHF_EXECINSTR);
    REFUSE(f.sh[Got].sh_offset+=4);
    REFUSE(f.ph[Load].p_filesz-=5);
#undef REFUSE
}

void addresses() {
    const auto layout=Fixture{}.parse();
    const auto check=[&](Word tp,Word block,bool valid) {
        std::array<Word,7> words{};
        for(unsigned i=0;i<7;++i)words[i]=block-tp+offsets[i];
        const std::array<Word,8> fields{block+7,block+6,block+4,block+5,block+3,block+2,block+1,block};
        assert(readerTlsMatches(layout,tp,block,words,fields)==valid);
        if(!valid)return;
        for(unsigned i=0;i<7;++i) {
            auto wrong=words;wrong[i]^=1;
            assert(!readerTlsMatches(layout,tp,block,wrong,fields));
        }
        for(unsigned i=0;i<8;++i) {
            auto aliased=fields;aliased[i]=fields[(i+1)%8];
            assert(!readerTlsMatches(layout,tp,block,words,aliased));
        }
        for(Word place:{0u,layout.places[1],layout.places[0]+1,0xfffffffcu}) {
            auto bad=layout;bad.places[0]=place;
            assert(!readerTlsMatches(bad,tp,block,words,fields));
        }
        // Even matching addresses and words cannot justify overlapping records.
        auto overlap=layout;overlap.offsets[0]=offsets[1];
        auto aliased=fields;aliased[0]=fields[1];words[0]=words[1];
        assert(!readerTlsMatches(overlap,tp,block,words,aliased));
    };
    check(0x1000,0x1040,true);
    check(0x2000,0x2040,true);
    // Feed internally consistent wrapped or unaligned addresses as well.
    check(0,0x1040,false);
    check(0x1001,0x1040,false);
    check(0x1000,0,false);
    check(0x1000,0x1000,false);
    check(0x1000,0x0ff0,false);
    check(0x1000,0x1041,false);
    check(0x1000,0xfffffffc,false);
    ReaderThread owner{5,0x1000,0x2000,3,0x1040,{0x1047,0x1046,0x1044,0x1045,0x1043,0x1042,0x1041,0x1040}};
    assert(owner.same(owner)&&!ReaderThread{}.same(ReaderThread{}));
    for(auto part:{&ReaderThread::tid,&ReaderThread::tp,&ReaderThread::adapter,
                   &ReaderThread::module,&ReaderThread::block}) {
        auto other=owner;
        ++(other.*part);
        assert(!owner.same(other));
    }
    for(unsigned i=0;i<owner.fields.size();++i) {
        auto other=owner;
        ++other.fields[i];
        assert(!owner.same(other));
    }
}
} // namespace

int main() {
    metadata();
    addresses();
    std::puts("PASS synthetic Reader TLS metadata and live addresses");
}
