# blyte — Native Blood Editor

A native editor with **fast** preview, tables, tasks, and code blocks.

## Features

- [x] Tabs and a separate preview tab
- [x] Case-insensitive find and replace
- [ ] External file change watching

> Clean typography, no Electron and no WebKit.

| Feature | Engine | Footprint |
| --- | --- | --- |
| Markdown | native blocks | ~0.2 ms |
| UI | Blood + ui | one binary |

```blood
let blocks = preview_blocks(tab.doc.text())
for block in blocks {
    draw_block(block)
}
```
