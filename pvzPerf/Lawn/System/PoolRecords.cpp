#include "PoolRecords.h"

namespace SaveRecordMapping
{
unsigned SavedActorID(unsigned id) noexcept
{
    if (id == UINT32_MAX)
        return 0;
    // The first positive wire generation that decodes to generation zero.
    constexpr unsigned zeroKey = (DATA_ARRAY_GENERATION_MASK + 1u) << DATA_ARRAY_KEY_SHIFT;
    return id & DATA_ARRAY_KEY_MASK ? id : zeroKey | id;
}
}
