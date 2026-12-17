# Руководство разработчика

[Главная страница проекта](../README.md) · [Руководство пользователя](user-guide.md) · [История версий](../CHANGELOG.md)

## Структура проекта

| Каталог | Назначение |
| --- | --- |
| [`goal-manager/src/windows`](../goal-manager/src/windows/) | Главное окно, отдельные диалоги добавления и редактирования |
| [`goal-manager/src/ui`](../goal-manager/src/ui/) | Форма Qt Designer, палитры и файлы QSS |
| [`goal-manager/src/core`](../goal-manager/src/core/) | Сущности, расчёт прогресса, валидация, настройки и журнал |
| [`goal-manager/src/models`](../goal-manager/src/models/) | Иерархическая модель целей и шагов |
| [`goal-manager/src/widgets`](../goal-manager/src/widgets/) | Шкала дедлайнов, уведомления и другие собственные виджеты |
| [`goal-manager/src/storage`](../goal-manager/src/storage/) | SQLite, файловое хранение и обмен JSON/XML |
| [`goal-manager/src/threads`](../goal-manager/src/threads/) | Фоновый разбор списка целей |
| [`goal-manager/src/network`](../goal-manager/src/network/) и [`api`](../goal-manager/src/api/) | Сетевой обмен по UDP и клиент праздников |
| [`tests`](../tests/) | Модульные проверки и сценарии интерфейса |
| [`goal-manager/resources`](../goal-manager/resources/) | Иконки и файл меню приложений Linux |
| [`goal-manager/examples`](../goal-manager/examples/) | Демонстрационные цели; импорт примера заменяет текущий список после подтверждения |
| [`.github/workflows`](../.github/workflows/) | Сборка и упаковка для Windows и Ubuntu |

Сущности предметной области: **цель** имеет название, срок и список шагов; **шаг** имеет название и отметку о выполнении. `GoalCalculator` вычисляет прогресс и просрочку; `GoalValidator` проверяет входные значения. `StoredGoal` представляет сохраняемые поля и шаги для хранения и обмена.

### Архитектура

```mermaid
flowchart LR
    User[Пользователь] --> MW[MainWindow]
    MW --> Model[ItemModel и QTreeView]
    MW --> Time[GoalTimelineWidget: шкала дедлайнов]
    MW --> Domain[Проверка данных и расчёт прогресса]
    MW --> DB[GoalDatabase]
    DB --> Sql[(SQLite)]
    MW --> IO[ProjectIO]
    IO --> Files[(JSON / XML)]
    MW --> Worker[GoalImporter: рабочий поток]
    Worker -->|результат и прогресс| MW
    MW --> HTTP[HolidayClient: HTTP и кэш]
    MW --> UDP[UdpSync: обнаружение и обмен сообщениями]
    MW --> Log[Журнал Qt: log.txt]
```

`GoalDatabase::replaceAll` сохраняет набор целей одной транзакцией. `ProjectIO` отвечает за форматы JSON и XML; проверять обмен следует на временных файлах. Рабочий поток читает и разбирает TXT/CSV, записывает пакет одной транзакцией через собственное соединение SQLite и читает результат. Главное окно получает сигналы прогресса и обновляет данные дерева целей. Импорт проекта JSON/XML использует отдельный путь через `ProjectIO`. UDP-режим обменивается сообщениями между экземплярами и не является механизмом автоматической репликации SQLite.

### Модель данных

```mermaid
classDiagram
    class Goal {
        title
        deadline
    }
    class Step {
        title
        done
    }
    Goal "1" *-- "0..*" Step : содержит
```

В SQLite шаги хранятся JSON-массивом в поле `steps` таблицы `goals`, а не в отдельной таблице. Прогресс рассчитывается из выполненных шагов и не хранится отдельно.

## Сборка

Требования: CMake ≥ 3.19, компилятор с C++17, Qt ≥ 6.4 (Core, Widgets, Network, Sql; для тестов — Test), драйвер QSQLITE. Сборку и упаковку выполняйте отдельно для каждой ОС.

### Windows x64

В Qt Creator откройте корневой `CMakeLists.txt`, выберите комплект **Desktop Qt с MinGW 64-bit**, затем настройте и соберите проект. Для командной строки откройте консоль с окружением этого же комплекта; должны быть доступны CMake, Ninja, компилятор и соответствующий Qt. Если CMake не находит Qt, передайте `-DCMAKE_PREFIX_PATH=<каталог установленного комплекта Qt>`.

Из корня репозитория:

```powershell
cmake -S . -B build-windows -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build-windows --parallel
cmake --install build-windows --prefix dist/windows/GoalManager-Windows-x64
Compress-Archive -Path dist/windows/GoalManager-Windows-x64 -DestinationPath dist/windows/GoalManager-1.0.2-Windows-x64.zip
```

Перед упаковкой проверьте дерево установки. Сохраните все DLL, Qt-плагины и ресурсы, добавленные при установке, вместе с исполняемым файлом; не архивируйте только EXE.

### Ubuntu 24.04 x64

```bash
sudo apt update
sudo apt install build-essential cmake ninja-build qt6-base-dev qt6-base-dev-tools libqt6sql6-sqlite qt6-wayland dpkg-dev desktop-file-utils
cmake -S . -B build-linux -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build-linux --parallel
(cd build-linux && cpack -G DEB)
mkdir -p dist/linux
cp build-linux/goal-manager_1.0.2_amd64.deb dist/linux/
```

Пакет из `dist/linux/` устанавливается по [инструкции для пользователя](../README.md#ubuntu-2404-x64). Собирайте пакет в окружении целевой версии Ubuntu: автоматически вычисляемые зависимости зависят от библиотек системы сборки.

## Тестирование

Сконфигурируйте сборку для вашей ОС с `-DBUILD_TESTING=ON`, затем выполните:

```text
cmake --build <каталог-сборки> --parallel
ctest --test-dir <каталог-сборки> --output-on-failure
```

Для многоконфигурационной сборки Visual Studio добавьте `--config Release` к `cmake --build` и `-C Release` к `ctest`.

| Группа | Что проверяет |
| --- | --- |
| `goal-manager-core` | Валидация, расчёт прогресса и сроков, JSON/XML, отклонение повреждённого проекта без изменения результата загрузки, сохранение и откат транзакции SQLite |
| `goal-manager-ui-smoke` | Заставка и изменение её размера, проверка SQL-даты, границы цветов дедлайна, кэш праздников, окно «О программе», создание и поиск цели, два шага и прогресс 50%, защита от удаления цели со строки шага, сохранение после перезапуска, пустая база без повторного появления демоцелей, отмена выхода и остановка UDP при закрытии окна |

Графический тест использует изолированные данные и режим Qt offscreen. CTest не заменяет проверку установленного графического приложения.

### Ручная проверка перед выпуском

Для каждой целевой ОС:

1. Из чистого каталога установите или распакуйте готовый дистрибутив и запустите приложение, не из IDE.
2. Создайте цель и два шага, отметьте один. Убедитесь, что прогресс равен 50% и срок виден на вкладке **Дедлайны**.
3. Перезапустите приложение; проверьте сохранение, поиск и редактирование цели.
4. На тестовых данных проверьте экспорт, импорт и удаление с подтверждением. Не импортируйте поверх рабочих данных без копии.
5. Сохраните фактический скриншот, название и версию ОС, коммит сборки и путь к артефакту. Проверьте появление `log.txt`; в отчёт включайте только записи без личных данных.

Результаты по версиям и средам запуска находятся в [материалах проверки](evidence/verification.md).

## Сборка дистрибутивов в GitHub Actions

[Workflow](../.github/workflows/release-check.yml) запускается для pull request и после изменений в `main`. Ручной запуск: **Actions → Build and verify distributions → Run workflow**. GitHub собирает Windows x64 (Qt 6.8.3, MSVC 2022) и Ubuntu 24.04 x64 на отдельных раннерах, выполняет CTest и сохраняет два артефакта. Проверка DEB в CI охватывает содержимое, файл меню и разрешение зависимостей через `apt-get -s`; она не запускает GUI установленного пакета.

### Комплект для выпуска

1. Откройте зелёный запуск Actions для коммита, на который будет указывать тег выпуска.
2. Скачайте оба артефакта и распакуйте внешние архивы Actions. Положите извлечённый Windows ZIP в `dist/windows/`, а DEB — в `dist/linux/`. Файлы XML содержат результаты CTest, а не программу.
3. Проверьте запуск обеих сборок по сценарию выше. В **GitHub Releases → Draft a new release** выберите тег выпуска на проверенном коммите и прикрепите эти два файла в **Assets**. Не добавляйте бинарники в Git. Автоматические архивы **Source code** не заменяют дистрибутивы.

Пакет, собранный в Debian 13, не подменяет артефакт Ubuntu 24.04. [Результаты проверок и сценарий демонстрации](evidence/verification.md).
