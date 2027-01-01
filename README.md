# blyte

Нативный текстовый и Markdown-редактор на языке [Blood](https://github.com/anomalyco/blood) и пакете `ui`. Переписан с нуля вместо C++/Qt-редактора lyte: один бинарь, GPU-окно, без Electron и WebKit.

## Возможности

- Вкладки: новая вкладка, переключение, закрытие; звёздочка/точка у файла с несохранёнными правками.
- Открытие и сохранение файлов через встроенный диалог пути; запись атомарная (`std.sys.Fs.write_atomic`).
- Поиск и замена по документу: вперёд/назад с зацикливанием, замена одного совпадения и всех сразу.
- Тёмная и светлая темы, масштаб шрифта, статусбар с числом строк и режимом.
- Markdown-превью: облегчённый текстовый рендер заголовков, списков, цитат и блоков кода.
- CLI: `--dark`, `--light`, `--preview`, `--help`, `--version`, список файлов.
- Headless-рендер кадра через рантайм `ui`: `--headless-render out.png --frames 3`.

## Горячие клавиши

- `Ctrl+N` — новая вкладка
- `Ctrl+O` — открыть файл
- `Ctrl+S` / `Ctrl+Shift+S` — сохранить / сохранить как
- `Ctrl+W` — закрыть вкладку
- `Ctrl+F` / `Ctrl+H` — панель поиска и замены
- `Ctrl+Shift+V` — переключить Markdown-превью
- `Ctrl+Shift+T` — переключить тему
- `Ctrl++` / `Ctrl+-` / `Ctrl+0` — масштаб шрифта
- `Ctrl+Q` — выход
- `Esc` — закрыть диалог или поиск

## Сборка и запуск

Нужен тулчейн Blood `0.0.30` и зависимости пакета `ui` (Clang 19+, Vulkan, `wgpu-native` v29, Wayland/XCB/xkbcommon/FreeType/HarfBuzz/Fontconfig).

```sh
export PATH="$HOME/.blood/bin:$PATH"
cd ~/projects/blyte
blood run
blood run -- README.md --preview
```

Сборка бинаря:

```sh
blood build blyte.main -o blyte
./blyte README.md
```

## Проверки

```sh
blood check
blood test
blood lint
```

Тесты покрывают разбор путей, поиск/замену с зацикливанием, Markdown-превью, операции над вкладками, реальное чтение/запись через `TempDir`, headless-отрисовку интерфейса и обработку сообщений.

## Файлы

- `main.blood` — состояние, UI и обработчики.
- `main_tests.blood` — тесты.
- `package.blood`, `package.lock` — манифест и зависимости.
