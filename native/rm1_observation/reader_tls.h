#pragma once
#include <array>
#include <cstdint>
#include <cstring>

namespace remarkable::rm1_observation::detail {
// Record order follows the C++ guards, never the order emitted by the linker.
inline constexpr const char *readerStateNames[]={
    "_ZN10remarkable14rm2_3_28_0_17214capture_detail7runningE",
    "_ZN10remarkable14rm2_3_28_0_17214capture_detail9reenteredE",
    "_ZN15reader_selected6detail5entryE",
    "_ZN23reader_identity_capture6detail7runningE",
    "_ZN23reader_identity_capture6detail9reenteredE",
    "_ZN27reader_insertion_post_order6detail7readingE",
    "_ZN27reader_insertion_post_order6detail9reenteredE"
};
using ReaderTlsWords=std::array<std::uint32_t,7>;
using ReaderFields=std::array<std::uint32_t,8>;
struct ReaderTls {
    ReaderTlsWords offsets{},places{};
};
struct ReaderThread {
    std::uint32_t tid=0,tp=0,adapter=0,module=0,block=0;
    ReaderFields fields{};
    bool same(const ReaderThread &other) const noexcept {
        return tid&&tp&&adapter&&module&&block&&tid==other.tid&&tp==other.tp&&
               adapter==other.adapter&&module==other.module&&block==other.block&&fields==other.fields;
    }
};
inline constexpr unsigned recordBytes(unsigned i) noexcept {return i==2?2:1;}
inline unsigned readerRecord(const char *name) noexcept {
    for(unsigned i=0;i<7;++i)if(std::strcmp(name,readerStateNames[i])==0)return i;
    return 7;
}
inline bool readerTlsMatches(const ReaderTls &layout,std::uint32_t tp,std::uint32_t block,
                             const ReaderTlsWords &words,const ReaderFields &fields) noexcept {
    // Only the observed ARM initial-exec model. Never add an unchecked slot
    // word to a pointer, and never touch the state at a candidate address.
    if(!tp||tp%4||block<=tp||block%4||block>UINT32_MAX-8)return false;
    unsigned active=0,field=0;
    for(unsigned i=0;i<7;++i) {
        const auto start=layout.offsets[i],place=layout.places[i];
        if(start>8-recordBytes(i)||!place||place%4||place>UINT32_MAX-4||
           words[i]!=block-tp+start)return false;
        for(unsigned j=0;j<i;++j)if(layout.places[j]==place)return false;
        for(unsigned j=0;j<recordBytes(i);++j) {
            const unsigned bit=1u<<(start+j);
            if((active&bit)||fields[field++]!=block+start+j)return false;
            active|=bit;
        }
    }
    return active==255;
}
}
