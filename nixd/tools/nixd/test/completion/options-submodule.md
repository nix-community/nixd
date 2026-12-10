# RUN: nixd --lit-test \

# RUN: --nixos-options-expr='{ dev = { _type = "option"; description = "dev submodule."; type = { name = "submodule"; description = "submodule"; getSubOptions = _: { enable = { _type = "option"; description = "Whether to enable dev."; type = { name = "bool"; description = "boolean"; }; }; }; }; }; }' \

# RUN: < %s | FileCheck %s

Completing inside a submodule-typed option should offer its sub-options.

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

```nix file:///completion.nix
{
  dev = {

  };
}
```

```json
{
  "jsonrpc": "2.0",
  "id": 1,
  "method": "textDocument/completion",
  "params": {
    "textDocument": {
      "uri": "file:///completion.nix"
    },
    "position": {
      "line": 2,
      "character": 4
    },
    "context": {
      "triggerKind": 1
    }
  }
}
```

```
     CHECK: "id": 1,
CHECK-NEXT: "jsonrpc": "2.0",
CHECK-NEXT: "result": {
CHECK-NEXT:   "isIncomplete": false,
CHECK-NEXT:   "items": [
CHECK-NEXT:     {
CHECK-NEXT:       "data": "",
CHECK-NEXT:       "detail": "nixos | bool (boolean)",
CHECK-NEXT:       "documentation": {
CHECK-NEXT:         "kind": "markdown",
CHECK-NEXT:         "value": "Whether to enable dev."
CHECK-NEXT:       },
CHECK-NEXT:       "insertText": "enable = ;",
CHECK-NEXT:       "insertTextFormat": 1,
CHECK-NEXT:       "kind": 4,
CHECK-NEXT:       "label": "enable",
CHECK-NEXT:       "score": 0
CHECK-NEXT:     }
CHECK-NEXT:   ]
CHECK-NEXT: }
```

```json
{ "jsonrpc": "2.0", "method": "exit" }
```
