#pragma once
#include <cstdint>

namespace ul::glassnx {
    inline bool NroAssetFits(std::uint64_t file_size,std::uint64_t base,
        std::uint64_t header_size,std::uint64_t offset,std::uint64_t size,std::uint64_t limit){
        return size>0 && size<=limit && base<=file_size && offset>=header_size &&
            offset<=file_size-base && size<=file_size-base-offset;
    }
}
