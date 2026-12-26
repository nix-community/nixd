#pragma once

#include <llvm/Config/llvm-config.h>
#include <llvm/Support/CommandLine.h>
#include <llvm/Support/VirtualFileSystem.h>

namespace lspserver {

inline void parseCommandLineOptions(int argc, const char *const *argv,
                                    llvm::StringRef Overview,
                                    const char *EnvVar) {
#if LLVM_VERSION_MAJOR >= 22
  auto VFS = llvm::vfs::getRealFileSystem();
  llvm::cl::ParseCommandLineOptions(argc, argv, Overview, /*Errs=*/nullptr,
                                    VFS.get(), EnvVar);
#else
  llvm::cl::ParseCommandLineOptions(argc, argv, Overview, /*Errs=*/nullptr,
                                    EnvVar);
#endif
}

} // namespace lspserver
