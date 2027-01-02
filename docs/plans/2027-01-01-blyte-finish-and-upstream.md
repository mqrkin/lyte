# blyte: добить локальный релиз и отправить issue в Blood

## Goal and done-when
Довести `~/projects/blyte` до чистого `v0.1.0` с максимальным локальным паритетом, открыть в `anomalyco/blood` только уникальные issue по шаблону и опубликовать `mqrkin/blyte` с этими ссылками.
Готово, когда: `blood check`/`test`/`lint` зелёные, есть install-скрипт, CHANGELOG, снимки, ссылки на issue в README; финальный коммит и тег `v0.1.0` запушены в `mqrkin/blyte`.

## Constraints and assumptions
- Blood НЕ принимает внешние PR (`CONTRIBUTING.md`), поэтому только issue; форк/патчи не публикуем и не пинним.
- `mqrkin/blyte` создаём/публикуем и issues открываем только после явного «да» пользователя.
- Репо на `master`, remote нет; baseline: этот план закоммичен, дерево чистое. Upstream-база для репро — актуальный `dev`, получаемый `gh api repos/anomalyco/blood/commits/dev --jq .sha` (локальный клон Blood не предполагается).
- `SharedDocument.session(owner).selection` уже публичен; `FieldChange`/`Target` приватны. Ln/Col и чтение выделения делаем без форка; программный replace с undo — тема issue.
- `std.os.args()` не включает argv[0]; `--headless-daemon` в ui — булев флаг без аргумента, следующий токен не потребляет.
- Живое окно не фокусируем; лицо проверяем headless-снимками, ручной чек-лист отдаём пользователю.
- Во всех verify: `export PATH="$HOME/.blood/bin:$PATH"; set -o pipefail`.

## Phase 1: локальный blyte (без публикации)

1. Проверить чистую базу.
   Verify: `export PATH="$HOME/.blood/bin:$PATH"; set -o pipefail; test -z "$(git status --porcelain)" && blood check && blood test 2>&1 | tail -5 && blood lint`. Done: дерево чистое, 18/18, 0 lint.

2. Вынести разбор CLI из `main()` в чистую `parse_cli(args: [str]) -> CliParse` в `main.blood` (вход без argv[0]); зафиксировать контракт: `--headless-daemon` не потребляет следующий токен, `--headless-render` и `--frames` потребляют по одному. Покрыть в `main_tests.blood`: `--`, `--help/-h`, `--version/-v`, `--dark --light`, неизвестный флаг, отсутствие аргумента у `--screenshot-*`/`--frames`, файлы после `--`, файл сразу после `--headless-daemon`, runtime-флаги `--headless-render <path>`/`--frames <N>`.
   Verify: `export PATH="$HOME/.blood/bin:$PATH"; set -o pipefail; blood check && blood test 2>&1 | tail -8 && blood lint`. Done: все ветки parse_cli покрыты, `--headless-daemon file.md` сохраняет `file.md` в файлах.

3. Добавить `scripts/install.sh` (принимает путь к готовому бинарю аргументом; без аргумента собирает `blood build blyte.main -o blyte`; ставит в переопределяемый `HOME`, desktop, иконка, `mkdir -p`) и `CHANGELOG.md` с `0.1.0`; сослаться на скрипт в `README.md`.
   Verify: `export PATH="$HOME/.blood/bin:$PATH"; set -o pipefail; bash -n scripts/install.sh && blood build blyte.main -o blyte && test_home=$(mktemp -d) && HOME="$test_home" ./scripts/install.sh "$PWD/blyte" && test -x "$test_home/.local/bin/blyte" && test -f "$test_home/.local/share/applications/blyte.desktop" && test -f "$test_home/.local/share/icons/hicolor/scalable/apps/blyte.svg" && test -s CHANGELOG.md && grep -q '0.1.0' CHANGELOG.md && grep -q 'scripts/install.sh' README.md && rm -rf "$test_home"`. Done: сборка с обычным HOME, установка раскладывает 3 файла, CHANGELOG и README на месте.

4. Добавить в `main_tests.blood` только непокрытые сценарии: rect-проверки `dialog_overwrite` и `dialog_ok`, а также `.Tick` с `s.persist=false` и `s.cli_override=true` (без gdbus), проверяя обнаружение внешнего изменения после `poll_files`.
   Verify: `export PATH="$HOME/.blood/bin:$PATH"; set -o pipefail; blood check && blood test 2>&1 | tail -8 && blood lint`. Done: новые проверки уникальны, findbar/banner не дублируются.

5. Реализовать без форка через `session(owner).selection`: `Ln X, Col Y` в статусбаре (1-based, символьная колонка UTF-8; при пустых вкладках или `preview_active` Ln/Col не показываются) и `Ctrl+B/I/K` с русскими дублями `и/ш/л` (для пустых вкладок/preview — no-op). Чистая `wrap_selection(text, anchor, caret, left, right) -> (str, ui.doc.Selection)`: `lo=min(anchor,caret)`, `hi=max(anchor,caret)`, оба клампятся к `0..text.len()`; при `lo<hi` новый текст `left+text[lo..hi]+right`, выделение `anchor=lo+left.len(), caret=hi+left.len()`; при `lo==hi` в `pos` вставляется `left+right`, `anchor=caret=pos+left.len()` (внутри маркеров).
   Verify: `export PATH="$HOME/.blood/bin:$PATH"; set -o pipefail; blood check && blood test 2>&1 | tail -8 && blood lint`. Done: тесты на Ln/Col с UTF-8/переводами строк/пустым/preview, точные каретки/выделение `wrap_selection` (включая `anchor>caret` и кламп), и headless-ввод через `ui.Scene.input_with` с замыканием-обёрткой `on`, возвращающим `ui.Cmds<Msg>`, для `ui.Input.Key` с `Ctrl+и/ш/л` и латиницей; после ввода проверяются итоговые `doc.text()` и `session(pane).selection`. Сброс undo после обёртки описан в README.

6. Пересобрать бинарь после шага 5, создать `docs/assets/`, отрендерить все 4 PNG прямо в `docs/assets/{edit,preview}-{dark,light}.png` из `docs/demo.md` через `./blyte ... --screenshot-*`; сослаться на них в `README.md`, обновить число тестов.
   Verify: `export PATH="$HOME/.blood/bin:$PATH"; set -o pipefail; blood build blyte.main -o blyte && mkdir -p docs/assets && ./blyte docs/demo.md --dark --screenshot-edit docs/assets/edit-dark.png && ./blyte docs/demo.md --light --screenshot-edit docs/assets/edit-light.png && ./blyte docs/demo.md --dark --screenshot-preview docs/assets/preview-dark.png && ./blyte docs/demo.md --light --screenshot-preview docs/assets/preview-light.png && for f in docs/assets/edit-dark.png docs/assets/edit-light.png docs/assets/preview-dark.png docs/assets/preview-light.png; do file "$f" | grep -q "PNG image data" && grep -q "$f" README.md || exit 1; done`. Done: 4 валидных PNG, все 4 ссылки в README.

## Phase 2: дубли, черновики и issue в anomalyco/blood

7. Проверить upstream `dev` и дубли по open+closed уточнёнными короткими запросами `in:title` с `--limit 100` и паузой `sleep 3`; учесть открытые #166 (FileDrop), #2552 (SharedDocument), #3273/#6568 (rich text), #9218 (clipboard), #11632 (hscroll), #9219 (wrapping field); #166 без новой репродукции версии/платформы не комментировать.
   Verify: `set -o pipefail; gh api repos/anomalyco/blood/commits/dev --jq .sha >/dev/null && for q in "gutter in:title" "line numbers in:title" "word wrap in:title" "soft wrap in:title" "horizontal scroll in:title" "rich text in:title" "clipboard in:title" "selection edit in:title"; do gh search issues --repo anomalyco/blood --state open --limit 100 --json number,title "$q" >/dev/null && sleep 3 && gh search issues --repo anomalyco/blood --state closed --limit 100 --json number,title "$q" >/dev/null && sleep 3 || exit 1; done && for n in 166 2552 3273 6568 9218 11632 9219; do gh issue view "$n" --repo anomalyco/blood >/dev/null || exit 1; done`. Done: для каждой темы дубль найден или подтверждено отсутствие в open+closed без 403.

8. Подготовить в `~/main/blyte-issues/` пары `N-slug.title` (одна строка) и `N-slug.md` только по уникальным проблемам; эталон скачать через `gh api repos/anomalyco/blood/contents/.github/ISSUE_TEMPLATE/feature_request.md --jq .content`; в каждом черновике секции `Problem`, `Proposed behavior`, `Alternatives`, полный вывод `blood --version` и `uname -srm`; без патчей, diff, сигнатур и рецептов.
   Verify: `export PATH="$HOME/.blood/bin:$PATH"; set -o pipefail; gh api repos/anomalyco/blood/contents/.github/ISSUE_TEMPLATE/feature_request.md --jq .content | base64 -d > /tmp/blyte-fr-template.md && test -s /tmp/blyte-fr-template.md && ver=$(blood --version) && srm=$(uname -srm) && arch=$(uname -m) && ls ~/main/blyte-issues/*.title ~/main/blyte-issues/*.md >/dev/null && for f in ~/main/blyte-issues/*.md; do test -s "$f" && grep -q 'Problem' "$f" && grep -q 'Proposed behavior' "$f" && grep -q 'Alternatives' "$f" && grep -Fq "$ver" "$f" && grep -Fq "$srm" "$f" && grep -Fq "$arch" "$f" && test -s "${f%.md}.title" && test "$(wc -l < "${f%.md}.title")" -eq 1 || exit 1; done`. Done: шаблон получен, черновики и заголовки проходят проверку секций/версии/архитектуры.

9. После явного подтверждения перенести одобренные пользователем пары в `~/main/blyte-issues/approved/` и открыть каждую индивидуально через `gh issue create --repo anomalyco/blood --title "$(cat N-slug.title)" --body-file N-slug.md --label enhancement`; не больше 3 новых issue за час, без bulk-скриптов.
   Verify: `set -o pipefail; ls ~/main/blyte-issues/approved/*.title >/dev/null && gh issue list --repo anomalyco/blood --author mqrkin --state open --limit 100 --json title --jq '.[].title' > /tmp/blyte-open-titles.txt && for t in ~/main/blyte-issues/approved/*.title; do grep -Fxq "$(cat "$t")" /tmp/blyte-open-titles.txt || exit 1; done && test "$(gh pr list --repo anomalyco/blood --author mqrkin --state all --json number --jq 'length')" = "0"`. Done: только одобренные черновики стали issue, лишних issue и PR нет.

10. Зафиксировать ссылки на открытые issue и оставшиеся ограничения в `README.md`, закоммитить.
    Verify: `export PATH="$HOME/.blood/bin:$PATH"; set -o pipefail; grep -q 'anomalyco/blood/issues' README.md && git add README.md && git commit -m "docs: link upstream issues" && test -z "$(git status --porcelain)" && blood test 2>&1 | tail -5`. Done: README ссылается на issue, дерево чистое, тесты зелёные.

## Phase 3: финальный тег и публикация blyte (после подтверждения)

11. Создать `v0.1.0` на финальном коммите, настроить `origin` (после создания `mqrkin/blyte`) и запушить `master` + тег; проверить, что опубликованный `origin/master` совпадает с локальным HEAD и тег виден на GitHub.
    Verify: `export PATH="$HOME/.blood/bin:$PATH"; set -o pipefail; test -z "$(git status --porcelain)" && git tag -f v0.1.0 && git push -u origin master && git push origin v0.1.0 && test "$(git rev-parse HEAD)" = "$(git rev-parse origin/master)" && git ls-remote --exit-code origin refs/heads/master >/dev/null && git ls-remote --exit-code origin refs/tags/v0.1.0 >/dev/null`. Done: финальный коммит с issue-ссылками и тег `v0.1.0` опубликованы и совпадают.

## Out of scope / risks
- Gutter, wrap/hscroll, FileDrop, clipboard, rich text и полноценный edit-with-undo — только после ответа мейнтейнеров; в blyte сейчас лишь доступное через публичный API.
- Риск автозакрытия issue из-за дубля/нехватки деталей: проверяем open+closed, версию, платформу и минимальный сценарий; лимит 3 новых issue/час.
