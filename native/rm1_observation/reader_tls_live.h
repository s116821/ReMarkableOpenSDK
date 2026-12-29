#pragma once
// Private ARM initial-exec observation. No state access, loading or callbacks into Qt.
#include "reader_tls.h"
#include <cstddef>
#include <link.h>
#include <sys/syscall.h>
#include <unistd.h>

namespace remarkable::rm1_observation::detail {
inline ReaderThread readerThread(std::uint32_t base,const ReaderFields &fields) noexcept {
    static_assert(sizeof(void*)==4);
    const auto tid=::syscall(SYS_gettid);
    if(!base||tid<=0)return {};
    ReaderThread out{std::uint32_t(tid),reinterpret_cast<std::uint32_t>(__builtin_thread_pointer()),base,0,0,fields};
    auto visit=+[](dl_phdr_info *info,std::size_t bytes,void *object)->int {
        auto &current=*static_cast<ReaderThread*>(object);
        if(info->dlpi_addr!=current.adapter)return 0;
        if(current.module||bytes<offsetof(dl_phdr_info,dlpi_tls_data)+sizeof(void*)||
           !info->dlpi_tls_modid||!info->dlpi_tls_data)return 1;
        current.module=info->dlpi_tls_modid;
        current.block=reinterpret_cast<std::uint32_t>(info->dlpi_tls_data);
        return 0;
    };
    if(::dl_iterate_phdr(visit,&out)!=0||!out.module||!out.block)return {};
    return out;
}
}
