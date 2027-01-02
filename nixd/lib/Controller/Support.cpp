#include "nixd/Controller/Controller.h"

#include <nixf/Basic/Diagnostic.h>
#include <nixf/Parse/Parser.h>
#include <nixf/Sema/VariableLookup.h>

#include <boost/asio/post.hpp>
#include <llvm/Support/MemoryBuffer.h>
#include <llvm/Support/Path.h>

#include <filesystem>
#include <mutex>

using namespace lspserver;
using namespace nixd;

std::shared_ptr<const NixTU> Controller::loadTU(std::string &File) const {
  {
    std::lock_guard G(TUsLock);
    if (auto It = TUs.find(File); It != TUs.end())
      return It->second;
    // \p File is canonical; the document may have been opened through a
    // symlink.
    for (const auto &Entry : TUs) {
      std::error_code EC;
      auto Canonical =
          std::filesystem::weakly_canonical(Entry.getKey().str(), EC);
      if (!EC && Canonical == File) {
        File = Entry.getKey().str();
        return Entry.getValue();
      }
    }
  }
  auto Buf = llvm::MemoryBuffer::getFile(File);
  if (!Buf)
    return nullptr;
  auto Src = std::make_shared<const std::string>((*Buf)->getBuffer().str());
  std::vector<nixf::Diagnostic> Diagnostics;
  std::shared_ptr<nixf::Node> AST = nixf::parse(*Src, Diagnostics);
  if (!AST)
    return nullptr;
  auto VLA = std::make_unique<nixf::VariableLookupAnalysis>(Diagnostics);
  VLA->runOnAST(*AST, llvm::sys::path::filename(File) == "flake.nix");
  return std::make_shared<NixTU>(std::move(Diagnostics), std::move(AST),
                                 std::move(VLA), Src);
}

void Controller::removeDocument(lspserver::PathRef File) {
  Store.removeDraft(File);
  {
    std::lock_guard _(TUsLock);
    TUs.erase(File);
  }
  publishDiagnostics(File, std::nullopt, "", {});
}

void Controller::actOnDocumentAdd(PathRef File,
                                  std::optional<int64_t> Version) {
  auto Action = [this, File = std::string(File), Version]() {
    auto Draft = Store.getDraft(File);
    std::shared_ptr<const std::string> Src = Draft->Contents;
    assert(Draft && "Added document is not in the store?");

    std::vector<nixf::Diagnostic> Diagnostics;
    std::shared_ptr<nixf::Node> AST =
        nixf::parse(*Draft->Contents, Diagnostics);

    if (!AST) {
      std::lock_guard G(TUsLock);
      publishDiagnostics(File, Version, *Src, Diagnostics);
      TUs.insert_or_assign(File, std::make_shared<NixTU>(std::move(Diagnostics),
                                                         std::move(AST),
                                                         /*VLA=*/nullptr, Src));
      return;
    }

    auto VLA = std::make_unique<nixf::VariableLookupAnalysis>(Diagnostics);
    VLA->runOnAST(*AST, llvm::sys::path::filename(File) == "flake.nix");

    publishDiagnostics(File, Version, *Src, Diagnostics);

    {
      std::lock_guard G(TUsLock);
      TUs.insert_or_assign(File, std::make_shared<NixTU>(std::move(Diagnostics),
                                                         std::move(AST),
                                                         std::move(VLA), Src));
      return;
    }
  };
  Action();
}

void Controller::createWorkDoneProgress(
    const lspserver::WorkDoneProgressCreateParams &Params) {
  if (ClientCaps.WorkDoneProgress)
    CreateWorkDoneProgress(Params, [](llvm::Expected<std::nullptr_t> Reply) {
      if (!Reply)
        elog("create workdone progress error: {0}", Reply.takeError());
    });
}

Controller::Controller(std::unique_ptr<lspserver::InboundPort> In,
                       std::unique_ptr<lspserver::OutboundPort> Out)
    : LSPServer(std::move(In), std::move(Out)) {

  // Life Cycle
  Registry.addMethod("initialize", this, &Controller::onInitialize);
  Registry.addNotification("initialized", this, &Controller::onInitialized);

  Registry.addMethod("shutdown", this, &Controller::onShutdown);

  // Text Document Synchronization
  Registry.addNotification("textDocument/didOpen", this,
                           &Controller::onDocumentDidOpen);
  Registry.addNotification("textDocument/didChange", this,
                           &Controller::onDocumentDidChange);

  Registry.addNotification("textDocument/didClose", this,
                           &Controller::onDocumentDidClose);

  // Language Features
  Registry.addMethod("textDocument/definition", this,
                     &Controller::onDefinition);
  Registry.addMethod("textDocument/documentSymbol", this,
                     &Controller::onDocumentSymbol);
  Registry.addMethod("textDocument/foldingRange", this,
                     &Controller::onFoldingRange);
  Registry.addMethod("textDocument/semanticTokens/full", this,
                     &Controller::onSemanticTokens);
  Registry.addMethod("textDocument/inlayHint", this, &Controller::onInlayHint);
  Registry.addMethod("textDocument/completion", this,
                     &Controller::onCompletion);
  Registry.addMethod("completionItem/resolve", this,
                     &Controller::onCompletionItemResolve);
  Registry.addMethod("textDocument/references", this,
                     &Controller::onReferences);
  Registry.addMethod("textDocument/documentHighlight", this,
                     &Controller::onDocumentHighlight);
  Registry.addMethod("textDocument/documentLink", this,
                     &Controller::onDocumentLink);
  Registry.addMethod("textDocument/codeAction", this,
                     &Controller::onCodeAction);
  Registry.addMethod("codeAction/resolve", this,
                     &Controller::onCodeActionResolve);
  Registry.addMethod("textDocument/hover", this, &Controller::onHover);
  Registry.addMethod("textDocument/formatting", this, &Controller::onFormat);
  Registry.addMethod("textDocument/rename", this, &Controller::onRename);
  Registry.addMethod("textDocument/prepareRename", this,
                     &Controller::onPrepareRename);

  // Workspace features
  Registry.addNotification("workspace/didChangeConfiguration", this,
                           &Controller::onDidChangeConfiguration);

  WorkspaceConfiguration = mkOutMethod<ConfigurationParams, llvm::json::Value>(
      "workspace/configuration");

  PublishDiagnostic = mkOutNotifiction<PublishDiagnosticsParams>(
      "textDocument/publishDiagnostics");
  CreateWorkDoneProgress =
      mkOutMethod<WorkDoneProgressCreateParams, std::nullptr_t>(
          "window/workDoneProgress/create");
  ShowDocument = mkOutMethod<ShowDocumentParams, ShowDocumentResult>(
      "window/showDocument");
  BeginWorkDoneProgress =
      mkOutNotifiction<ProgressParams<WorkDoneProgressBegin>>("$/progress");
  ReportWorkDoneProgress =
      mkOutNotifiction<ProgressParams<WorkDoneProgressReport>>("$/progress");
  EndWorkDoneProgress =
      mkOutNotifiction<ProgressParams<WorkDoneProgressEnd>>("$/progress");
}
