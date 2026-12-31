/// \file
/// \brief Implementation of [Folding Range].
/// [Folding Range]:
/// https://microsoft.github.io/language-server-protocol/specifications/lsp/3.17/specification/#textDocument_foldingRange

#include "CheckReturn.h"
#include "Convert.h"

#include "nixd/Controller/Controller.h"

#include <algorithm>
#include <boost/asio/post.hpp>
#include <cctype>
#include <lspserver/Logger.h>
#include <lspserver/Protocol.h>
#include <nixf/Basic/Nodes/Attrs.h>
#include <nixf/Basic/Nodes/Expr.h>
#include <nixf/Basic/Nodes/Lambda.h>
#include <nixf/Basic/Nodes/Simple.h>
#include <utility>
#include <vector>

using namespace nixd;
using namespace lspserver;
using namespace nixf;

namespace {

/// Maximum recursion depth to prevent stack overflow on deeply nested ASTs.
constexpr size_t MaxRecursionDepth = 256;

/// Check if the range spans multiple lines (2+ lines required for folding).
bool isMultiLine(const lspserver::Range &R) {
  return R.start.line < R.end.line;
}

/// Create a FoldingRange from an LSP Range with "region" kind.
FoldingRange toFoldingRange(const lspserver::Range &R) {
  FoldingRange FR;
  FR.startLine = R.start.line;
  FR.startCharacter = R.start.character;
  FR.endLine = R.end.line;
  FR.endCharacter = R.end.character;
  FR.kind = FoldingRange::REGION_KIND;
  return FR;
}

/// Add a folding range if the node spans multiple lines.
void addFoldingRange(const Node &N, std::vector<FoldingRange> &Ranges,
                     llvm::StringRef Src) {
  auto R = toLSPRange(Src, N.range());
  if (isMultiLine(R))
    Ranges.emplace_back(toFoldingRange(R));
}

/// Collect folding ranges from AST nodes recursively.
/// \param AST The AST node to process
/// \param Ranges Output vector to collect folding ranges
/// \param Src Source text for position conversion
/// \param Depth Current recursion depth (for stack overflow protection)
void collectFoldingRanges(const Node *AST, std::vector<FoldingRange> &Ranges,
                          llvm::StringRef Src, size_t Depth = 0) {
  if (!AST || Depth >= MaxRecursionDepth)
    return;

  switch (AST->kind()) {
  case Node::NK_ExprAttrs: {
    addFoldingRange(*AST, Ranges, Src);
    const auto &Attrs = static_cast<const ExprAttrs &>(*AST);
    if (Attrs.binds()) {
      for (const Node *Ch : Attrs.binds()->children())
        collectFoldingRanges(Ch, Ranges, Src, Depth + 1);
    }
    break;
  }
  case Node::NK_ExprList: {
    addFoldingRange(*AST, Ranges, Src);
    for (const Node *Ch : AST->children())
      collectFoldingRanges(Ch, Ranges, Src, Depth + 1);
    break;
  }
  case Node::NK_ExprLambda: {
    addFoldingRange(*AST, Ranges, Src);
    const auto &Lambda = static_cast<const ExprLambda &>(*AST);
    if (const auto *Body = Lambda.body())
      collectFoldingRanges(Body, Ranges, Src, Depth + 1);
    break;
  }
  case Node::NK_ExprLet: {
    addFoldingRange(*AST, Ranges, Src);
    const auto &Let = static_cast<const ExprLet &>(*AST);
    if (const auto *Attrs = Let.attrs())
      collectFoldingRanges(Attrs, Ranges, Src, Depth + 1);
    if (const auto *E = Let.expr())
      collectFoldingRanges(E, Ranges, Src, Depth + 1);
    break;
  }
  case Node::NK_ExprWith: {
    addFoldingRange(*AST, Ranges, Src);
    const auto &With = static_cast<const ExprWith &>(*AST);
    if (const auto *W = With.with())
      collectFoldingRanges(W, Ranges, Src, Depth + 1);
    if (const auto *E = With.expr())
      collectFoldingRanges(E, Ranges, Src, Depth + 1);
    break;
  }
  case Node::NK_ExprIf: {
    addFoldingRange(*AST, Ranges, Src);
    const auto &If = static_cast<const ExprIf &>(*AST);
    if (const auto *Cond = If.cond())
      collectFoldingRanges(Cond, Ranges, Src, Depth + 1);
    if (const auto *Then = If.then())
      collectFoldingRanges(Then, Ranges, Src, Depth + 1);
    if (const auto *Else = If.elseExpr())
      collectFoldingRanges(Else, Ranges, Src, Depth + 1);
    break;
  }
  case Node::NK_ExprString:
    // Multiline strings are foldable regions
    addFoldingRange(*AST, Ranges, Src);
    break;
  default:
    // Other node types may contain foldable children, recurse into them
    for (const Node *Ch : AST->children())
      collectFoldingRanges(Ch, Ranges, Src, Depth + 1);
    break;
  }
}

/// If \p Line is a `#region`/`#endregion` marker comment — the spelling
/// vscode-nix-ide's language configuration defines for Nix
/// (`^\s*#\s*#?region\b`) — return true and set \p IsStart and \p HashCol
/// (the column of the leading '#').
bool parseRegionMarker(llvm::StringRef Line, bool &IsStart, unsigned &HashCol) {
  size_t I = 0;
  while (I < Line.size() && (Line[I] == ' ' || Line[I] == '\t'))
    ++I;
  if (I >= Line.size() || Line[I] != '#')
    return false;
  HashCol = static_cast<unsigned>(I);
  ++I;
  while (I < Line.size() && (Line[I] == ' ' || Line[I] == '\t'))
    ++I;
  if (I < Line.size() && Line[I] == '#')
    ++I;
  auto WordAt = [&Line, I](llvm::StringRef Word) {
    if (!Line.substr(I).starts_with(Word))
      return false;
    size_t After = I + Word.size();
    return After >= Line.size() ||
           !(std::isalnum(static_cast<unsigned char>(Line[After])) ||
             Line[After] == '_');
  };
  if (WordAt("endregion")) {
    IsStart = false;
    return true;
  }
  if (WordAt("region")) {
    IsStart = true;
    return true;
  }
  return false;
}

/// Collect folding ranges for `#region`/`#endregion` marker comments.
/// Editors ignore language-configuration folding markers entirely when an
/// LSP folding-range provider is registered (VSCode does), so marker
/// regions must be reported here alongside the structural ranges to fold
/// at all. Unmatched markers are ignored, matching editor behaviour.
void collectRegionRanges(llvm::StringRef Src,
                         std::vector<FoldingRange> &Ranges) {
  std::vector<std::pair<unsigned, unsigned>> Open;
  unsigned LineNo = 0;
  size_t Pos = 0;
  while (Pos <= Src.size()) {
    size_t Eol = Src.find('\n', Pos);
    if (Eol == llvm::StringRef::npos)
      Eol = Src.size();
    llvm::StringRef Line = Src.substr(Pos, Eol - Pos);
    bool IsStart = false;
    unsigned HashCol = 0;
    if (parseRegionMarker(Line, IsStart, HashCol)) {
      if (IsStart) {
        Open.emplace_back(LineNo, HashCol);
      } else if (!Open.empty()) {
        auto [StartLine, StartCol] = Open.back();
        Open.pop_back();
        if (LineNo > StartLine) {
          FoldingRange FR;
          FR.startLine = StartLine;
          FR.startCharacter = StartCol;
          FR.endLine = LineNo;
          FR.endCharacter = static_cast<unsigned>(Line.size());
          FR.kind = FoldingRange::REGION_KIND;
          Ranges.emplace_back(FR);
        }
      }
    }
    if (Eol == Src.size())
      break;
    Pos = Eol + 1;
    ++LineNo;
  }
}

/// True if the line ranges of \p A and \p B partially overlap (cross)
/// without one fully containing the other. Editor folding models (e.g.
/// VSCode's sanitizeAndMerge) discard a range that overlaps a preceding
/// range without being contained by it, so the emitted set must be
/// properly nested.
bool rangesCross(const FoldingRange &A, const FoldingRange &B) {
  return (A.startLine < B.startLine && B.startLine < A.endLine &&
          A.endLine < B.endLine) ||
         (B.startLine < A.startLine && A.startLine < B.endLine &&
          B.endLine < A.endLine);
}

bool crossesAnyMarker(const FoldingRange &R,
                      const std::vector<FoldingRange> &Markers) {
  for (const auto &M : Markers) {
    if (rangesCross(R, M))
      return true;
  }
  return false;
}

} // namespace

/// \brief Handle textDocument/foldingRange LSP request.
///
/// Collects foldable regions from the document's AST including attribute sets,
/// lists, lambdas, let/with/if expressions, and multiline strings, plus
/// `#region`/`#endregion` marker comment ranges. Marker ranges are
/// text-based and can cross structural ranges (e.g. a region whose
/// `#endregion` sits just past the enclosing let's last binding, beyond
/// that let's range end); structural ranges crossing a marker range are
/// dropped so the emitted set stays properly nested, and the result is
/// sorted by start line (outermost first for equal starts).
///
/// \param Params Request parameters containing the document URI
/// \param Reply Callback to return the list of folding ranges
void Controller::onFoldingRange(const FoldingRangeParams &Params,
                                Callback<std::vector<FoldingRange>> Reply) {
  using CheckTy = std::vector<FoldingRange>;
  auto Action = [Reply = std::move(Reply), URI = Params.textDocument.uri,
                 this]() mutable {
    return Reply([&]() -> llvm::Expected<CheckTy> {
      const auto TU = CheckDefault(getTU(URI.file().str()));
      const auto AST = CheckDefault(getAST(*TU));
      try {
        auto Ranges = std::vector<FoldingRange>();
        collectFoldingRanges(AST.get(), Ranges, TU->src());
        auto MarkerRanges = std::vector<FoldingRange>();
        collectRegionRanges(TU->src(), MarkerRanges);
        Ranges.erase(std::remove_if(Ranges.begin(), Ranges.end(),
                                    [&MarkerRanges](const FoldingRange &R) {
                                      return crossesAnyMarker(R, MarkerRanges);
                                    }),
                     Ranges.end());
        Ranges.insert(Ranges.end(), MarkerRanges.begin(), MarkerRanges.end());
        std::sort(Ranges.begin(), Ranges.end(),
                  [](const FoldingRange &A, const FoldingRange &B) {
                    if (A.startLine != B.startLine)
                      return A.startLine < B.startLine;
                    if (A.endLine != B.endLine)
                      return A.endLine > B.endLine;
                    return A.startCharacter < B.startCharacter;
                  });
        return Ranges;
      } catch (std::exception &E) {
        elog("textDocument/foldingRange failed: {0}", E.what());
        return CheckTy{};
      }
    }());
  };
  boost::asio::post(Pool, std::move(Action));
}
