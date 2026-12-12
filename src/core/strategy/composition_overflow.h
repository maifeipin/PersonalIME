#pragma once

#include <cstddef>
#include <string>
#include "smart_macro.h"

namespace ime {

// Shared composition-buffer overflow policy used by both the Windows service and the macOS client.
//
// Contract:
// - Characters beyond the buffer cap are never silently swallowed: they are counted in `dropped`.
// - While `dropped > 0`, the visible composition is a truncated prefix of what the user typed, so
//   neither candidate commits nor raw-composition commits may proceed.
// - A financial v-number beyond the supported digit range blocks candidate commits (no conversion exists),
//   but raw commit stays allowed because the raw composition is exactly what the user typed.
// - Backspace first consumes dropped characters, restoring the exact pre-overflow state.
struct CompositionOverflow {
    template <typename StringT, typename CharT>
    static bool TryAppend(StringT& comp, std::size_t& dropped, CharT ch, std::size_t cap) {
        if (dropped > 0 || comp.length() >= cap) {
            ++dropped;
            return false;
        }
        comp.push_back(ch);
        return true;
    }

    // Returns true when a visible character was removed from comp, false when a dropped character was consumed.
    template <typename StringT>
    static bool Backspace(StringT& comp, std::size_t& dropped) {
        if (dropped > 0) {
            --dropped;
            return false;
        }
        if (!comp.empty()) {
            comp.pop_back();
        }
        return true;
    }

    static bool BlocksCandidateCommit(const std::string& codeUtf8, std::size_t dropped) {
        return dropped > 0 || SmartMacroProcessor::IsVNumberOverflow(codeUtf8);
    }

    static bool BlocksRawCommit(std::size_t dropped) {
        return dropped > 0;
    }
};

} // namespace ime
