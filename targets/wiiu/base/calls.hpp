#pragma once
// Stepping in where the game calls a function of the system: there is no table of those on the Wii U, so it is done at each call.
#include <cstdint>

namespace base {

namespace detail { bool ReplaceCallTo(uint32_t offset, void* to); }

// `offset`: the call itself. False (and logged) if there is none.
template <class R, class... A> bool ReplaceCall(uint32_t offset, R (*ours)(A...)) { return detail::ReplaceCallTo(offset, reinterpret_cast<void*>(ours)); }

}  // namespace base
