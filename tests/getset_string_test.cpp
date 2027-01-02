/*
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at https://mozilla.org/MPL/2.0/.
 */

// Regression test for #22: saving multiple string parameters. The GetSet
// handler reuses one stack buffer for every request and passes it to
// ParamsApi as a fixed-size array that is read back as a C string, so
// decoding a short value after a long one must not leave the previous
// tail behind.

#include <array>
#include <cassert>
#include <cstdint>
#include <cstring>
#include <string>
#include "libdcnode/legacy/uavcan/protocol/param/getset.h"
#include "libdcnode/params.h"

// The decoder buffer and the ParamsApi string array must agree in size;
// both default to 56, and nothing else enforces it.
static_assert(MAX_STRING_LENGTH == STRING_MAX_SIZE,
              "MAX_STRING_LENGTH must match STRING_MAX_SIZE");

namespace
{
std::array<StringParamValue_t, 4> storage{};

void store(ParamIndex_t param_idx, const StringParamValue_t value)
{
    std::memcpy(storage[param_idx], value, sizeof(StringParamValue_t));
}

std::string stored_string(ParamIndex_t param_idx)
{
    const char* value = reinterpret_cast<const char*>(storage[param_idx]);
    return std::string(value, strlenSafely(value, STRING_MAX_SIZE));
}

uint8_t decode_into(const std::string& value, uint8_t* val_string)
{
    std::array<uint8_t, 3 + 64> payload{};
    uint16_t index = 0;
    uint8_t tag = PARAM_VALUE_STRING;
    auto length = static_cast<uint8_t>(value.size());
    canardEncodeScalar(payload.data(), 0, 13, &index);
    canardEncodeScalar(payload.data(), 13, 3, &tag);
    canardEncodeScalar(payload.data(), 16, 8, &length);
    for (std::size_t idx = 0; idx < value.size(); idx++)
    {
        canardEncodeScalar(payload.data(), 24 + 8 * idx, 8, &value[idx]);
    }

    CanardRxTransfer transfer{};
    transfer.payload_head = payload.data();
    transfer.payload_len = static_cast<uint16_t>(3 + value.size());
    return uavcanParamGetSetDecodeString(&transfer, val_string);
}
} // namespace

int main()
{
    // One buffer reused across requests, as in the GetSet handler.
    // Poisoned first so a missing tail clear fails deterministically.
    uint8_t val_string[STRING_MAX_SIZE];
    std::memset(val_string, 0xFF, sizeof(val_string));

    const std::string long_value(40, 'A');
    assert(decode_into(long_value, val_string) == long_value.size());
    store(0, val_string);
    assert(stored_string(0) == long_value);

    assert(decode_into("hi", val_string) == 2);
    for (int idx = 2; idx < STRING_MAX_SIZE; idx++)
    {
        assert(val_string[idx] == 0);
    }
    store(1, val_string);
    assert(stored_string(1) == "hi");
    assert(stored_string(0) == long_value);

    assert(decode_into("", val_string) == 0);
    store(2, val_string);
    assert(stored_string(2).empty());

    const std::string full_value(STRING_MAX_SIZE, 'B');
    assert(decode_into(full_value, val_string) == STRING_MAX_SIZE);
    store(3, val_string);
    assert(stored_string(3) == full_value);

    // Overlong values report their true length so the handler can reject
    // them before anything is stored.
    assert(decode_into(std::string(60, 'C'), val_string) == 60);
    return 0;
}
