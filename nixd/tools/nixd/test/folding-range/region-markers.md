# RUN: nixd --lit-test < %s | FileCheck %s

Test folding ranges for #region/#endregion marker comments: marker ranges
are reported alongside structural ranges, nested markers pair innermost
first, and unclosed or glued (`#regionNoSpace`) markers are ignored.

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

```nix file:///test.nix
{
  # region Helpers
  x = 1;
  # region Nested
  y = 2;
  # endregion Nested
  z = 3;
  # endregion Helpers
  #regionNoSpace
  w = 4;
  #endregionNoSpace
  # region Unclosed
  v = 5;
}
```

<-- textDocument/foldingRange(2)

```json
{
   "jsonrpc": "2.0",
   "id": 2,
   "method": "textDocument/foldingRange",
   "params":{
      "textDocument":{
         "uri":"file:///test.nix"
      }
   }
}
```

We expect folding ranges for:
1. Outer attribute set (lines 0-13), structural
2. Outer marker region (lines 1-7)
3. Nested marker region (lines 3-5)
Ranges are returned sorted by start line, outermost first.
Glued markers (`#regionNoSpace`) and the unclosed marker produce no range.

```
     CHECK:  "id": 2,
CHECK-NEXT:  "jsonrpc": "2.0",
CHECK-NEXT:  "result": [
CHECK-NEXT:    {
CHECK-NEXT:      "endCharacter": 1,
CHECK-NEXT:      "endLine": 13,
CHECK-NEXT:      "kind": "region",
CHECK-NEXT:      "startLine": 0
CHECK-NEXT:    },
CHECK-NEXT:    {
CHECK-NEXT:      "endCharacter": 21,
CHECK-NEXT:      "endLine": 7,
CHECK-NEXT:      "kind": "region",
CHECK-NEXT:      "startCharacter": 2,
CHECK-NEXT:      "startLine": 1
CHECK-NEXT:    },
CHECK-NEXT:    {
CHECK-NEXT:      "endCharacter": 20,
CHECK-NEXT:      "endLine": 5,
CHECK-NEXT:      "kind": "region",
CHECK-NEXT:      "startCharacter": 2,
CHECK-NEXT:      "startLine": 3
CHECK-NEXT:    }
CHECK-NEXT:  ]
CHECK-NEXT:}
```

```json
{"jsonrpc":"2.0","method":"exit"}
```
