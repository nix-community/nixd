# RUN: nixd --lit-test < %s | FileCheck %s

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

```nix file:///string.nix
"ordinary text"
```

```json
{
  "jsonrpc": "2.0",
  "id": 2,
  "method": "textDocument/definition",
  "params": {
    "textDocument": {
      "uri": "file:///string.nix"
    },
    "position": {
      "line": 0,
      "character": 4
    }
  }
}
```

```
CHECK:       "id": 2,
CHECK-NEXT:  "jsonrpc": "2.0",
CHECK-NEXT:  "result": null
```

```json
{
  "jsonrpc": "2.0",
  "method": "exit"
}
```
