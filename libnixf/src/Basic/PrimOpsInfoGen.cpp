#include <nix/expr/eval-settings.hh>
#include <nix/expr/eval.hh>
#include <nix/expr/primops.hh>
#include <nix/flake/settings.hh>

#include <iostream>

namespace {

void printPrimOp(const nix::PrimOp &PrimOp) {
  std::cout << "  {" << "\"" << PrimOp.name << "\", {\n";

  // .args
  std::cout << "    .Args = {";
  for (size_t I = 0; I < PrimOp.args.size(); ++I) {
    std::cout << "\"" << PrimOp.args[I] << "\"";
    if (I + 1 < PrimOp.args.size()) {
      std::cout << ", ";
    }
  }
  std::cout << "},\n";

  // .arity
  std::cout << "    .Arity = " << PrimOp.arity << ",\n";

  // .doc
  std::cout << "    .Doc = R\"xabc(" << PrimOp.doc.value_or("") << ")xabc\",\n";

  // .internal
  std::cout << "    .Internal = " << (PrimOp.internal ? "true" : "false")
            << ",\n";

  std::cout << "  }},\n";
}

} // namespace

int main(int argc, char **argv) {
  std::freopen(argv[1], "w", stdout);
  nix::initGC();
  // Generate .cpp file that inject all primops into a custom vector.
  // This is used by the language server to provide documentation,
  // but omit the implementation of primops.
  std::cout << "#include <nixf/Sema/PrimOpInfo.h>" << "\n\n";
  std::cout << "std::map<std::string, nixf::PrimOpInfo> nixf::PrimOpsInfo = {"
            << '\n';
  for (const auto &PrimOp : nix::RegisterPrimOp::primOps())
    printPrimOp(PrimOp);

  // Nix adds the flake builtins (such as getFlake) to
  // EvalSettings::extraPrimOps instead of registering them through
  // RegisterPrimOp.
  nix::flake::Settings FlakeSettings;
  bool ReadOnlyMode = true;
  nix::EvalSettings EvalSettings(ReadOnlyMode);
  FlakeSettings.configureEvalSettings(EvalSettings);
  for (const auto &PrimOp : EvalSettings.extraPrimOps)
    printPrimOp(PrimOp);

  std::cout << "};\n";
  return 0;
}
