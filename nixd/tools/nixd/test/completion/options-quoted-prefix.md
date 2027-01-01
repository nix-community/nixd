# RUN: nixd --lit-test \
# RUN: --nixos-options-expr="{ foo.\"a.b\".c = { _type = \"option\"; }; foo.\"d.e\" = { _type = \"option\"; }; }" \
# RUN: < %s | FileCheck %s

<-- initialize(0)

```json
{
   "jsonrpc":"2.0",
   "id":0,
   "method":"initialize",
   "params":{
      "processId":123,
      "rootPath":"",
      "capabilities":{
      },
      "trace":"off"
   }
}
```


<-- textDocument/didOpen


```nix file:///prefix.nix
{ foo.a }
```

The quoted name must also replace a prefix that was already typed.

```json
{
    "jsonrpc": "2.0",
    "id": 1,
    "method": "textDocument/completion",
    "params": {
        "textDocument": {
            "uri": "file:///prefix.nix"
        },
        "position": {
            "line": 0,
            "character": 7
        },
        "context": {
            "triggerKind": 1
        }
    }
}
```

```
     CHECK: "id": 1,
     CHECK:   "label": "a.b",
     CHECK:   "newText": "\"a.b\"",
```


```json
{"jsonrpc":"2.0","method":"exit"}
```
