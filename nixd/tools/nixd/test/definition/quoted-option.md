# RUN: nixd --nixos-options-expr="{ \"quoted option\".declarationPositions = [ { file = \"/option\"; line = 8; column = 7; } ]; }" \
# RUN: --lit-test < %s | FileCheck %s

```json
{
  "jsonrpc": "2.0",
  "id": 0,
  "method": "initialize",
  "params": {
    "processId": 123,
    "rootPath": "",
    "capabilities": {}
  }
}
```

```nix file:///quoted-option.nix
{ "quoted option" = 1; }
```

```json
{
  "jsonrpc": "2.0",
  "id": 2,
  "method": "textDocument/definition",
  "params": {
    "textDocument": {
      "uri": "file:///quoted-option.nix"
    },
    "position": {
      "line": 0,
      "character": 8
    }
  }
}
```

```
CHECK:       "id": 2,
CHECK-NEXT:  "jsonrpc": "2.0",
CHECK-NEXT:  "result": {
CHECK-NEXT:    "range": {
CHECK-NEXT:      "end": {
CHECK-NEXT:        "character": 6,
CHECK-NEXT:        "line": 7
CHECK-NEXT:      },
CHECK-NEXT:      "start": {
CHECK-NEXT:        "character": 6,
CHECK-NEXT:        "line": 7
CHECK-NEXT:      }
CHECK-NEXT:    },
CHECK-NEXT:    "uri": "file:///option"
CHECK-NEXT:  }
```

```json
{
  "jsonrpc": "2.0",
  "method": "exit"
}
```
