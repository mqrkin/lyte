# blyte: добить локальный релиз и отправить issue в Blood

## Goal and done-when
Довести `~/projects/blyte` до чистого `v0.1.0` с максимальным локальным паритетом и отправить в `anomalyco/blood` отдельные issue по реальным пробелам `pkg/ui`.
Готово, когда: `blood check`/`test`/`lint` зелёные, есть install-скрипт, CHANGELOG, снимки и тег; `mqrkin/blyte` опубликован; после поиска дублей открыты только уникальные issue по шаблону (без PR и без дублирования #166).

## Constraints and assumptions
- Blood НЕ принимает внешние PR (`CONTRIBUTING.md`), поэтому только issue; форк/патчи не публикуем и не пинним.
- `mqrkin/blyte` создаём/публикуем и issues открываем только после явного «да» пользователя.
- Репо сейчас на `master`, remote нет; baseline: этот план закоммичен, дерево чистое. Upstream-база для проверки воспроизводимости — актуальный `dev` из `anomalyco/blood`, получаемый через `gh api repos/anomalyco/blood/commits/dev --jq .sha` (локальный клон Blood не предполагается).
- `SharedDocument.session(owner).selection` уже публичен; `FieldChange`/`Target` приватны. Ln/Col и чтение выделения делаем без форка; программный replace с undo — тема issue.
- `std.os.args()` не включает argv[0]; `--headless-daemon` в ui — булев флаг без аргумента, следующий токен не потребляет.
- Живое окно не фокусируем; лицо проверяем headless-снимками, ручной чек-лист отдаём пользователю.
- Во всех verify: `export PATH="$HOME/.blood/bin:$PATH"; set -o pipefail`.

## Phase 1: локальный релиз blyte

1. Проверить чистую базу и зелёные проверки (план уже закоммичен, повторный commit не нужен).
   Verify: `export PATH="$HOME/.blood/bin:$PATH"; set -o pipefail; test -z "$(git status --porcelain)" && blood check && blood test 2>&1 | tail -5 && blood lint`. Done: дерево чистое, 18/18, 0 lint.

2. Вынести разбор CLI из `main()` в чистую `parse_cli(args: [str]) -> CliParse` в `main.blood` (вход без argv[0]); зафиксировать контракт: `--headless-daemon` не потребляет следующий токен, `--headless-render` и `--frames` потребляют по одному. Покрыть в `main_tests.blood`: `--`, `--help/-h`, `--version/-v`, `--dark --light`, неизвестный флаг, отсутствие аргумента у `--screenshot-*`/`--frames`, файлы после `--`, файл сразу после `--headless-daemon`, runtime-флаги `--headless-render <path>`/`--frames <N>`.
   Verify: `export PATH="$HOME/.blood/bin:$PATH"; set -o pipefail; blood check && blood test 2>&1 | tail -8 && blood lint`. Done: все ветки parse_cli покрыты, `--headless-daemon file.md` сохраняет `file.md` в файлах.

3. Добавить `scripts/install.sh` (принимает путь к готовому бинарю аргументом; без аргумента собирает `blood build blyte.main -o blyte`; ставит в переопределяемый `HOME`, desktop, иконка, `mkdir -p`) и `CHANGELOG.md` с `0.1.0`; сослаться на скрипт в `README.md`.
   Verify: `export PATH="$HOME/.blood/bin:$PATH"; set -o pipefail; bash -n scripts/install.sh && blood build blyte.main -o blyte && test_home=$(mktemp -d) && HOME="$test_home" ./scripts/install.sh "$PWD/blyte" && test -x "$test_home/.local/bin/blyte" && test -f "$test_home/.local/share/applications/blyte.desktop" && test -f "$test_home/.local/share/icons/hicolor/scalable/apps/blyte.svg" && grep -q 'scripts/install.sh' README.md && rm -rf "$test_home"`. Done: сборка идёт с обычным HOME, установка раскладывает 3 файла в чистый HOME без повторной загрузки пакетов.

4. Добавить в `main_tests.blood` только непокрытые сценарии: rect-проверки `dialog_overwrite` и `dialog_ok`, а также `.Tick` с `s.persist=false` и `s.cli_override=true` (без gdbus), проверяя обнаружение внешнего изменения после `poll_files`.
   Verify: `export PATH="$HOME/.blood/bin:$PATH"; set -o pipefail; blood check && blood test 2>&1 | tail -8 && blood lint`. Done: новые проверки уникальны, findbar/banner не дублируются.

5. Реализовать без форка через публичный `session(owner).selection`: `Ln X, Col Y` в статусбаре (1-based, символьная колонка UTF-8; при пустых вкладках или `preview_active` Ln/Col не показываются) и `Ctrl+B/I/K` с русскими дублями `и/ш/л`; для пустых вкладок/preview хоткеи — no-op. Чистая `wrap_selection(text, anchor, caret, left, right) -> (str, Selection)`: при непустом `[lo,hi)` новый текст `left+sel+right`, выделение `[lo+left.len(), hi+left.len()]`; при пустой каретке в `pos` вставляется `left+right`, `anchor=caret=pos+left.len()` (внутри маркеров).
   Verify: `export PATH="$HOME/.blood/bin:$PATH"; set -o pipefail; blood check && blood test 2>&1 | tail -8 && blood lint`. Done: тесты на Ln/Col с UTF-8/переводами строк и пустым/preview состоянием, точные каретки/выделение после обёртки, плюс headless-ввод клавиш через `ui.Scene` (`Input.Key` с `Ctrl+и/ш/л` и латиницей), проверяющий срабатывание `v.key`; сброс undo после обёртки описан в README.

6. Пересобрать бинарь после шага 5, создать `docs/assets/`, отрендерить все 4 PNG прямо в `docs/assets/{edit,preview}-{dark,light}.png` из `docs/demo.md` через `./blyte ... --screenshot-*`; сослаться на них в `README.md`, обновить число тестов.
   Verify: `export PATH="$HOME/.blood/bin:$PATH"; set -o pipefail; blood build blyte.main -o blyte && mkdir -p docs/assets && ./blyte docs/demo.md --dark --screenshot-edit docs/assets/edit-dark.png && ./blyte docs/demo.md --light --screenshot-edit docs/assets/edit-light.png && ./blyte docs/demo.md --dark --screenshot-preview docs/assets/preview-dark.png && ./blyte docs/demo.md --light --screenshot-preview docs/assets/preview-light.png && for f in docs/assets/edit-dark.png docs/assets/edit-light.png docs/assets/preview-dark.png docs/assets/preview-light.png; do file "$f" | grep -q "PNG image data" && grep -q "$f" README.md || exit 1; done`. Done: 4 валидных PNG, все 4 ссылки в README.

7. Финальный локальный коммит и тег `v0.1.0`; после подтверждения создать `mqrkin/blyte` (уточнить видимость), настроить `origin` и запушить `master` + тег.
   Verify: `export PATH="$HOME/.blood/bin:$PATH"; set -o pipefail; test -z "$(git status --porcelain)" && git rev-parse --verify refs/tags/v0.1.0 && git ls-remote --exit-code origin refs/heads/master >/dev/null && git ls-remote --exit-code origin refs/tags/v0.1.0 >/dev/null`. Done: дерево чистое, тег существует локально и на GitHub.

## Phase 2: issue в anomalyco/blood (не зависит от шага 7)

8. Проверить upstream `dev` (`gh api repos/anomalyco/blood/commits/dev --jq .sha`) и дубли по open и closed короткими запросами для каждой темы; учесть уже известные открытые #166 (FileDrop), #2552 (SharedDocument), #3273/#6568 (rich text), #9218 (clipboard), #11632 (hscroll), #9219 (wrapping field) и не дублировать их; #166 без новой репродукции версии/платформы не комментировать.
   Verify: `set -o pipefail; gh api repos/anomalyco/blood/commits/dev --jq .sha >/dev/null && for q in "gutter" "line numbers" "wrap" "horizontal scroll" "rich text" "clipboard" "SharedDocument selection" "FileDrop"; do gh search issues --repo anomalyco/blood --state open --limit 10 "$q" && gh search issues --repo anomalyco/blood --state closed --limit 10 "$q" || exit 1; done; gh issue view 166 --repo anomalyco/blood >/dev/null && gh issue view 2552 --repo anomalyco/blood >/dev/null && gh issue view 3273 --repo anomalyco/blood >/dev/null && gh issue view 9218 --repo anomalyco/blood >/dev/null && gh issue view 11632 --repo anomalyco/blood >/dev/null`. Done: для каждой темы дубль найден или подтверждено отсутствие в open+closed.

9. Подготовить в `~/main/blyte-issues/` отдельные черновики только по уникальным проблемам (например, gutter номеров строк и/или toggle wrap, если не дубли): пары `N-slug.title` (одна строка заголовка) и `N-slug.md`; эталонный шаблон скачать через `gh api repos/anomalyco/blood/contents/.github/ISSUE_TEMPLATE/feature_request.md --jq .content`, в каждом черновике секции `Problem`, `Proposed behavior`, `Alternatives`, версия `blood --version` и ОС/архитектура; без патчей, diff, сигнатур и рецептов.
   Verify: `export PATH="$HOME/.blood/bin:$PATH"; set -o pipefail; gh api repos/anomalyco/blood/contents/.github/ISSUE_TEMPLATE/feature_request.md --jq .content | base64 -d > /tmp/blyte-fr-template.md && test -s /tmp/blyte-fr-template.md && blood --version && uname -srm && ls ~/main/blyte-issues/*.title ~/main/blyte-issues/*.md >/dev/null && for f in ~/main/blyte-issues/*.md; do test -s "$f" && grep -q 'Problem' "$f" && grep -q 'Proposed behavior' "$f" && grep -q 'Alternatives' "$f" && grep -q '0.0.30' "$f" && grep -qi 'linux' "$f" && test -s "${f%.md}.title" && test "$(wc -l < "${f%.md}.title")" -eq 1 || exit 1; done`. Done: шаблон получен, все черновики и заголовки проходят проверку секций/версии/платформы.

10. После явного подтверждения открыть черновики индивидуально через `gh issue create --repo anomalyco/blood --title "$(cat N-slug.title)" --body-file N-slug.md --label enhancement`; не больше 3 новых issue за час, без bulk-скриптов; #166 не трогать без свежей репродукции.
    Verify: `set -o pipefail; gh issue list --repo anomalyco/blood --author mqrkin --state open --json title --jq '.[].title' > /tmp/blyte-open-titles.txt && for t in ~/main/blyte-issues/*.title; do grep -Fxq "$(cat "$t")" /tmp/blyte-open-titles.txt || exit 1; done && test "$(gh pr list --repo anomalyco/blood --author mqrkin --state all --json number --jq 'length')" = "0"`. Done: каждому согласованному черновику соответствует открытая issue, PR от mqrkin нет.

11. Зафиксировать ссылки на открытые issue и оставшиеся ограничения в `README.md` blyte, закоммитить, проверить тесты.
    Verify: `export PATH="$HOME/.blood/bin:$PATH"; set -o pipefail; git add README.md && git commit -m "docs: link upstream issues" && grep -q 'anomalyco/blood/issues' README.md && test -z "$(git status --porcelain)" && blood test 2>&1 | tail -5`. Done: README ссылается на issues, дерево чистое, тесты зелёные.

## Out of scope / risks
- Gutter, wrap/hscroll, FileDrop, clipboard, rich text и полноценный edit-with-undo — только после ответа мейнтейнеров; в blyte сейчас лишь доступное через публичный API.
- Риск автозакрытия issue из-за дубля/нехватки деталей: проверяем open+closed, версию, платформу и минимальный сценарий; лимит 3 новых issue/час.
