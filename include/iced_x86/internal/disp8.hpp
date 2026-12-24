// SPDX-License-Identifier: MIT
// Copyright (C) 2018-present iced project and contributors

#pragma once
#include "iced_x86/tuple_type.hpp"

namespace iced_x86::internal {
// Helper function to get disp8n scale factor for EVEX instructions
// tuple_type is the TupleType enum value
// is_broadcast indicates if broadcast is enabled (b bit in EVEX P2)
constexpr uint32_t get_evex_disp8n(uint32_t tuple_type, bool is_broadcast) noexcept {
	// TupleType enum values and their scale factors:
	// N1=0, N2=1, N4=2, N8=3, N16=4, N32=5, N64=6 -> scale = 1 << tuple_type
	// For broadcast types (N*B*), use the broadcast scale if b=1, else non-broadcast scale
	switch (static_cast<TupleType>(tuple_type)) {
		case TupleType::N1: return 1;
		case TupleType::N2: return 2;
		case TupleType::N4: return 4;
		case TupleType::N8: return 8;
		case TupleType::N16: return 16;
		case TupleType::N32: return 32;
		case TupleType::N64: return 64;
		case TupleType::N8B4: return is_broadcast ? 4 : 8;
		case TupleType::N16B4: return is_broadcast ? 4 : 16;
		case TupleType::N32B4: return is_broadcast ? 4 : 32;
		case TupleType::N64B4: return is_broadcast ? 4 : 64;
		case TupleType::N16B8: return is_broadcast ? 8 : 16;
		case TupleType::N32B8: return is_broadcast ? 8 : 32;
		case TupleType::N64B8: return is_broadcast ? 8 : 64;
		case TupleType::N4B2: return is_broadcast ? 2 : 4;
		case TupleType::N8B2: return is_broadcast ? 2 : 8;
		case TupleType::N16B2: return is_broadcast ? 2 : 16;
		case TupleType::N32B2: return is_broadcast ? 2 : 32;
		case TupleType::N64B2: return is_broadcast ? 2 : 64;
		default: return 1;
	}
}

} // namespace iced_x86::internal
