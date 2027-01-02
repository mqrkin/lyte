# blyte

Нативный текстовый и Markdown-редактор на языке [Blood](https://github.com/anomalyco/blood) и пакете `ui`. Переписан с нуля вместо C++/Qt-редактора lyte: один бинарь, GPU-окно, без Electron и WebKit.

## Возможности

- Вкладки редакторов с кнопкой закрытия, эллипсисом длинных имён, точкой у несохранённых файлов и переключением `Ctrl+Tab`.
- Markdown-превью отдельной вкладкой, привязанной к редактору: `Ctrl+Shift+V` открывает превью, повторное нажатие возвращает к исходнику; закрытие редактора закрывает превью.
- Нативный рендер превью: заголовки, абзацы, списки, чекбоксы, цитаты с полосой, таблицы, блоки кода в карточке, горизонтальные линии.
- Открытие и сохранение файлов через встроенный диалог пути; запись атомарная (`std.sys.Fs.write_atomic`). `Ctrl+S` для untitled предлагает `~/untitled.txt` (или папку текущего файла), `Save As` спрашивает подтверждение перед перезаписью существующего файла.
- Поиск и замена без учёта регистра: `Ctrl+F` — только поиск, `Ctrl+H` — с заменой; счётчик `1 / 3`, `3 found`, `No results`, зацикливание вперёд/назад.
- Тёмная и светлая темы с сохранением в `~/.config/blyte/blyte.conf` (`themeMode`, `fontPt`); в режиме `system` тема следует порталу/GNOME/GTK и опрашивается на лету. `--dark`/`--light` перекрывают тему на сессию.
- Внешние изменения файла: опрос диска, баннер `File changed on disk` с кнопками Reload/Dismiss; после Dismiss тот же контент не всплывает повторно, а новый — всплывает.
- Диалоги для несохранённых изменений при закрытии вкладки/выходе, ошибок открытия/сохранения и подтверждения перезаписи.
- Статусбар: имя, число строк и символов, `Ln X, Col Y` (1-based, символьная колонка UTF-8), UTF-8, подсказка режима; заголовок окна показывает имя файла, точку изменений и режим превью.
- Markdown-обёртки выделения: `Ctrl+B` (`**жирный**`), `Ctrl+I` (`*курсив*`), `Ctrl+K` (`` `код` ``), один undo-шаг, скролл не прыгает.
- Нелатинская раскладка: основные хоткеи продублированы для русских клавиш.
- CLI: `-h/--help`, `-v/--version`, `--dark`, `--light` (взаимоисключающие), `--preview`, `--screenshot-edit P`, `--screenshot-preview P`, `--`, список файлов.
- Headless-рендер кадра через рантайм `ui`: `--headless-render out.png --frames 3`.

## Горячие клавиши

- `Ctrl+N` — новая вкладка
- `Ctrl+O` — открыть файл
- `Ctrl+S` / `Ctrl+Shift+S` — сохранить / сохранить как
- `Ctrl+W` — закрыть вкладку (при несохранённых правках спросит)
- `Ctrl+Tab` / `Ctrl+Shift+Tab` — следующая / предыдущая вкладка
- `Ctrl+F` / `Ctrl+H` — поиск / поиск с заменой
- `Ctrl+B` / `Ctrl+I` / `Ctrl+K` — обернуть выделение в `**`, `*`, `` ` `` (в русской раскладке `и`/`ш`/`л`)
- `Ctrl+Shift+V` — превью / исходник
- `Ctrl+Shift+T` — переключить тему
- `Ctrl++` / `Ctrl+-` / `Ctrl+0` — зум 8–24 pt, сброс на 11 pt
- `Ctrl+Q` — выход (с последовательным предложением сохранить грязные вкладки)
- `Esc` — закрыть диалог или поиск

## Сборка и запуск

Нужен тулчейн Blood `0.0.30` и зависимости пакета `ui` (Clang 19+, Vulkan, `wgpu-native` v29, Wayland/XCB/xkbcommon/FreeType/HarfBuzz/Fontconfig).

```sh
export PATH="$HOME/.blood/bin:$PATH"
cd ~/projects/blyte
blood run
blood run -- docs/demo.md --preview
```

Сборка бинаря:

```sh
blood build blyte.main -o blyte
./blyte docs/demo.md
```

Установка в `~/.local` (бинарь, desktop-файл, иконка):

```sh
./scripts/install.sh                # собрать через blood и установить
./scripts/install.sh path/to/blyte  # установить готовый бинарь (blood не нужен)
```

## Проверки

```sh
blood check
blood test
blood lint
```

25 тестов покрывают пути/суффиксы, разбор CLI, поиск и замену без учёта регистра, парсер Markdown-блоков, вкладки и превью-слоты, watcher внешних изменений, диалоги несохранённых изменений/перезаписи/ошибок, реальное чтение-запись через `TempDir`, конфиг темы/шрифта, `Ln/Col`, обёртки `Ctrl+B/I/K` (латиница и кириллица, undo, фокус в поиске), headless-отрисовку и обработчики сообщений.

## Ограничения пакета `ui` (не фейкованы)

Эти пункты lyte нельзя реализовать через публичный API `pkg/ui` без форка библиотеки, поэтому они осознанно не эмулируются. Соответствующие issue в upstream:

- gutter с номерами строк (`Ctrl+L`) — у `View.editor` нет такой опции ([#15172](https://github.com/anomalyco/blood/issues/15172)); отключение переноса строк (`Alt+Z`) и горизонтальный скролл — [#9219](https://github.com/anomalyco/blood/issues/9219), [#8549](https://github.com/anomalyco/blood/issues/8549), [#11632](https://github.com/anomalyco/blood/issues/11632);
- drag&drop файлов — `HostCap.FileDrop` в `ui` зарезервирован, но события не доставляются ([#166](https://github.com/anomalyco/blood/issues/166));
- кликабельные ссылки и inline-жирный/курсив в превью — рендерятся нативными блоками без HTML-движка ([#3273](https://github.com/anomalyco/blood/issues/3273), [#6568](https://github.com/anomalyco/blood/issues/6568));
- копирование/вставка через команды `ui` и публичное состояние истории `SharedDocument` — [#9218](https://github.com/anomalyco/blood/issues/9218), [#2552](https://github.com/anomalyco/blood/issues/2552).

## Снимки

![Редактор, тёмная тема](docs/assets/edit-dark.png)

![Редактор, светлая тема](docs/assets/edit-light.png)

![Превью, тёмная тема](docs/assets/preview-dark.png)

![Превью, светлая тема](docs/assets/preview-light.png)

## Файлы

- `main.blood` — состояние, UI, парсер превью и обработчики.
- `main_tests.blood` — тесты.
- `docs/demo.md` — демо-markdown для превью.
- `assets/blyte.desktop`, `assets/blyte.svg` — интеграция в систему.
- `package.blood`, `package.lock` — манифест и зависимости.
