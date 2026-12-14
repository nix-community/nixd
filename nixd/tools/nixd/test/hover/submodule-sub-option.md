# RUN: nixd --lit-test \

# RUN: --nixos-options-expr="{ dev = { _type = \"option\"; description = \"dev submodule.\"; type = { name = \"submodule\"; description = \"submodule\"; getSubOptions = _: { enable = { _type = \"option\"; description = \"Whether to enable dev.\"; type = { name = \"bool\"; description = \"boolean\"; }; }; }; }; }; }" \

# RUN: < %s | FileCheck %s

Hovering a sub-option of a submodule-typed option should show the sub-option's own type and description.

<-- initialize(0)

```json
{
  "jsonrpc": "2.0",
  "id": 0,
  "method": "initialize",
  "params": {
    "processId": 123,
    "rootPath": "",
    "capabilities": {},
    "trace": "off"
  }
}
```

<-- textDocument/didOpen

```nix file:///basic.nix
{ dev.enable = true; }
```

<-- textDocument/hover(3)

```json
{
  "jsonrpc": "2.0",
  "id": 3,
  "method": "textDocument/hover",
  "params": {
    "textDocument": {
      "uri": "file:///basic.nix"
    },
    "position": {
      "line": 0,
      "character": 8
    }
  }
}
```

```
     CHECK:  "id": 3,
CHECK-NEXT:  "jsonrpc": "2.0",
CHECK-NEXT:  "result": {
CHECK-NEXT:    "contents": {
CHECK-NEXT:      "kind": "markdown",
CHECK-NEXT:      "value": "bool (boolean)\n\nWhether to enable dev."
CHECK-NEXT:    },
```

```json
{ "jsonrpc": "2.0", "method": "exit" }
```
