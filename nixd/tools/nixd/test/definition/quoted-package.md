# RUN: nixd --nixpkgs-expr="{ \"quoted package\".meta.position = \"/package:33\"; }" \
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

```nix file:///quoted-package.nix
pkgs."quoted package"
```

```json
{
  "jsonrpc": "2.0",
  "id": 2,
  "method": "textDocument/definition",
  "params": {
    "textDocument": {
      "uri": "file:///quoted-package.nix"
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
CHECK-NEXT:        "character": 0,
CHECK-NEXT:        "line": 33
CHECK-NEXT:      },
CHECK-NEXT:      "start": {
CHECK-NEXT:        "character": 0,
CHECK-NEXT:        "line": 33
CHECK-NEXT:      }
CHECK-NEXT:    },
CHECK-NEXT:    "uri": "file:///package"
CHECK-NEXT:  }
```

```json
{
  "jsonrpc": "2.0",
  "method": "exit"
}
```
