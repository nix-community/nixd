//===--- DraftStore.h - File contents container -----------------*- C++ -*-===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#pragma once

#include "Path.h"
#include "llvm/ADT/StringMap.h"
#include <cstdint>
#include <memory>
#include <mutex>
#include <optional>
#include <string>

namespace lspserver {

/// A thread-safe container for files opened in a workspace, addressed by
/// filenames. The contents are owned by the DraftStore.
/// Each time a draft is updated, it is assigned a version. This can be
/// specified by the caller or incremented from the previous version.
class DraftStore {
public:
  struct Draft {
    std::shared_ptr<const std::string> Contents;
    std::string Version;
  };

  /// \return Contents of the stored document.
  /// For untracked files, a std::nullopt is returned.
  std::optional<Draft> getDraft(PathRef File) const;

  /// Replace contents of the draft for \p File with \p Contents.
  /// If version is empty, one will be automatically assigned.
  /// Returns the version.
  std::string addDraft(PathRef File, llvm::StringRef Version,
                       llvm::StringRef Contents);

  /// Remove the draft from the store.
  void removeDraft(PathRef File);

  /// LSP defines file versions as numbers that increase.
  /// treats them as opaque and therefore uses strings instead.
  static std::string encodeVersion(std::optional<int64_t> LSPVersion);

private:
  mutable std::mutex Mutex;
  llvm::StringMap<Draft> Drafts;
};

} // namespace lspserver
