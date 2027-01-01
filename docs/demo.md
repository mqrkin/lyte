# blyte — Native Blood Editor

Нативный редактор с **быстрым** превью, таблицами, задачами и блоками кода.

## Возможности

- [x] Вкладки и превью отдельной вкладкой
- [x] Поиск и замена без учёта регистра
- [ ] Слежение за файлом на диске

> Чистая типографика, без Electron и WebKit.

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
