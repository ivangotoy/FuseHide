// Copyright (C) 2026 XiaoTong6666
// SPDX-License-Identifier: Apache-2.0
//
// Renames that moved hidden targets, kept applied to the applied config. The compiled config is
// the applied config plus every recorded move, in order. Each new rename is applied once to that
// result instead of replaying every earlier move: a rename on the FUSE thread then costs one move,
// however many renames came before it. The moves are replayed only when another config is applied.
#pragma once

#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "fusehide/core/state.hpp"
#include "fusehide/policy/path_policy.hpp"

namespace fusehide {

class RenamedHiddenTargets {
   public:
    // The applied config plus every recorded move. The reference stays valid until the next call.
    const HideConfig& Apply(const std::shared_ptr<const HideConfig>& applied) {
        if (applied != base_) {
            base_ = applied;
            moved_ = applied ? *applied : HideConfig{};
            for (const auto& [fromRelative, toRelative] : moves_) {
                AddRenamedHiddenTargets(&moved_, fromRelative, toRelative);
            }
        }
        return moved_;
    }

    // Applies one rename to Apply(applied) and records it when it moved a target. A rename that
    // moves nothing leaves the config unchanged (AddRenamedHiddenTargets) and is not recorded.
    bool Add(const std::shared_ptr<const HideConfig>& applied, std::string_view fromRelative,
             std::string_view toRelative) {
        Apply(applied);
        if (!AddRenamedHiddenTargets(&moved_, fromRelative, toRelative))
            return false;
        moves_.emplace_back(fromRelative, toRelative);
        return true;
    }

   private:
    std::vector<std::pair<std::string, std::string>> moves_;
    std::shared_ptr<const HideConfig> base_;
    HideConfig moved_;
};

}  // namespace fusehide
