# blyte: добить локальный релиз и отправить issue в Blood

## Goal and done-when
Довести `~/projects/blyte` до чистого `v0.1.0` с максимальным локальным паритетом и отправить в `anomalyco/blood` отдельные issue по реальным пробелам `pkg/ui`.
Готово, когда: `blood check`/`test`/`lint` зелёные, есть install-скрипт, CHANGELOG, снимки и тег; `mqrkin/blyte` опубликован; после поиска дублей открыты issue по шаблонам (без PR и без дубля #166).

## Constraints and assumptions
- Апстрим Blood НЕ принимает внешние PR (`CONTRIBUTING.md`), поэтому в план входят только issue; локальный форк/патчи не публикуем и не пинним, если не появится отдельной задачи.
- `mqrkin/blyte` создаём/публикуем и issues открываем только после явного «да» пользователя.
- Репозиторий сейчас на ветке `master`, remote нет; `origin/dev` у Blood — база для проверки воспроизводимости issue.
- `SharedDocument.session(owner).selection` уже публичен; `FieldChange`/`Target` приватны, поэтому Ln/Col и чтение выделения делаем без форка, а программный replace с undo — тема issue.
- Живое окно не фокусируем; лицо проверяем headless-снимками, ручной чек-лист отдаём пользователю.
- Во всех verify: `export PATH="$HOME/.blood/bin:$PATH"; set -o pipefail`.
- Текущее состояние: `HEAD=32ab10e`, 18 тестов, `docs/plans/` пока untracked.

## Phase 1: локальный релиз blyte

1. Закоммитить этот план и проверить чистую базу с реальным `master`.
   Файлы: `docs/plans/2027-01-01-blyte-finish-and-upstream.md`. Verify: `export PATH="$HOME/.blood/bin:$PATH"; set -o pipefail; git add docs/plans && git commit -m "docs: add blyte finish plan" && test -z "$(git status --porcelain)" && blood check && blood test && blood lint`. Done: дерево чистое, 3 проверки зелёные.

2. Вынести разбор CLI из `main()` в чистую `parse_cli(args: [str]) -> CliParse` в `main.blood`; покрыть в `main_tests.blood`: `--`, `--help/-h`, `--version/-v`, `--dark --light`, неизвестный флаг, отсутствие аргумента у `--screenshot-*`, файлы после `--`, а также runtime-флаги `--headless-render <path>`, `--frames <N>`, `--headless-daemon`.
   Verify: `export PATH="$HOME/.blood/bin:$PATH"; set -o pipefail; blood check && blood test 2>&1 | tail -8 && blood lint`. Done: ветки parse_cli покрыты, коды/сообщения CLI не изменились.

3. Добавить `scripts/install.sh` (сборка `blood build blyte.main -o blyte`, установка в переопределяемый `HOME`, desktop, иконка, `mkdir -p`) и `CHANGELOG.md` с `0.1.0`; сослаться на скрипт в `README.md`.
   Verify: `export PATH="$HOME/.blood/bin:$PATH"; set -o pipefail; bash -n scripts/install.sh && test_home=$(mktemp -d) && HOME="$test_home" ./scripts/install.sh && test -x "$test_home/.local/bin/blyte" && test -f "$test_home/.local/share/applications/blyte.desktop" && test -f "$test_home/.local/share/icons/hicolor/scalable/apps/blyte.svg" && grep -q 'scripts/install.sh' README.md && rm -rf "$test_home"`. Done: установка реально раскладывает 3 файла в чистый HOME.

4. Добавить в `main_tests.blood` только непокрытые сценарии: отрисовка `dialog_overwrite` и `dialog_ok` (error), а также `.Tick` с `s.persist=false` и `s.cli_override=true` (без вызова gdbus), проверяя обнаружение внешнего изменения после `poll_files`.
   Verify: `export PATH="$HOME/.blood/bin:$PATH"; set -o pipefail; blood check && blood test 2>&1 | tail -8 && blood lint`. Done: новые проверки уникальны, существующие findbar/banner не дублируются.

5. Реализовать без форка доступное через публичный `session(owner).selection`: `Ln X, Col Y` в статусбаре (1-based, символьная колонка UTF-8) и `Ctrl+B/I/K` с русскими дублями `и/ш/л` (обёртка выделения или пустой каретки через пересборку текста и восстановление позиции).
   Verify: `export PATH="$HOME/.blood/bin:$PATH"; set -o pipefail; blood check && blood test 2>&1 | tail -8 && blood lint`. Done: тесты на Ln/Col с UTF-8/переводами строк, обёртку выделения и пустой каретки, русские хоткеи; ограничение undo после обёртки описано в README.

6. Отрендерить `docs/assets/{edit,preview}-{dark,light}.png` из `docs/demo.md` через `./blyte ... --screenshot-*`; сослаться на них в `README.md`, обновить число тестов и ограничения.
   Verify: `export PATH="$HOME/.blood/bin:$PATH"; set -o pipefail; ./blyte docs/demo.md --dark --screenshot-edit /tmp/e-d.png && ./blyte docs/demo.md --light --screenshot-preview /tmp/p-l.png && file docs/assets/*.png`. Done: 4 валидных PNG и README ссылается на них.

7. Финальный локальный коммит, тег `v0.1.0`, затем после подтверждения создать `mqrkin/blyte` (уточнить видимость), настроить `origin` и запушить `master` + тег.
   Verify: `export PATH="$HOME/.blood/bin:$PATH"; set -o pipefail; test -z "$(git status --porcelain)" && git tag --list v0.1.0 && git ls-remote --exit-code origin refs/heads/master refs/tags/v0.1.0`. Done: репо и тег видны на GitHub.

## Phase 2: issue в anomalyco/blood

8. Проверить дубли по открытым и закрытым issue для каждого кандидата: selection/edit+undo, line-number gutter, wrap toggle/hscroll, clipboard handoff, rich inline text/links.
   Verify: `set -o pipefail; gh search issues --repo anomalyco/blood --state open --limit 20 "SharedDocument edit selection"; gh search issues --repo anomalyco/blood --state closed --limit 20 "gutter line numbers"; gh search issues --repo anomalyco/blood --state open --limit 20 "word wrap horizontal scroll"; gh search issues --repo anomalyco/blood --state open --limit 20 "clipboard exit"; gh search issues --repo anomalyco/blood --state open --limit 20 "rich text links preview"; gh issue view 166 --repo anomalyco/blood; gh issue view 2552 --repo anomalyco/blood`. Done: для каждой темы найден дубль или подтверждено отсутствие; #166 FileDrop не дублируем.

9. По результатам поиска подготовить отдельные feature-request issue строго по шаблону `feature_request.md`: только версия `blood --version`, ОС/архитектура, пользовательская проблема, ожидаемое поведение; без патчей, diff, сигнатур и рецептов реализации; один issue = одна проблема.
   Verify: `export PATH="$HOME/.blood/bin:$PATH"; set -o pipefail; blood --version && uname -srm && test -f .github/ISSUE_TEMPLATE/feature_request.md || true`. Done: черновики issue локально в `~/main/blyte-issues/`, каждый проходит чек-лист CONTRIBUTING.

10. После явного подтверждения открыть issue через `gh issue create --repo anomalyco/blood --template feature_request.md` (не批量: только индивидуальные, не больше лимитов GitHub); существующий #166 при необходимости дополнить только новыми данными версии/платформы.
    Verify: `set -o pipefail; gh issue list --repo anomalyco/blood --author mqrkin --state all --limit 20`. Done: открыты только согласованные issue, дублей и PR нет.

11. Зафиксировать ссылки на issues и оставшиеся ограничения в `README.md` blyte, закоммитить.
    Verify: `export PATH="$HOME/.blood/bin:$PATH"; set -o pipefail; grep -q 'anomalyco/blood/issues' README.md && git status --short && blood test 2>&1 | tail -5`. Done: README ссылается на issue, тесты зелёные.

## Out of scope / risks
- Реализация gutter, wrap/hscroll, FileDrop, clipboard, rich text и полноценного edit-with-undo — после ответа мейнтейнеров; в blyte сейчас только доступное через публичный API.
- Риск отклонения/автозакрытия issue из-за дубля или нехватки деталей: проверяем шаблон, версию и минимальный сценарий перед отправкой.
