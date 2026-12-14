# Менеджер целей

Настольное приложение для управления целями, шагами и сроками. Цели хранятся локально в SQLite. Для переноса данных доступны экспорт и импорт в JSON и XML.

## Windows x64

1. Распакуйте весь архив `GoalManager-Windows-x64.zip` в отдельную папку.
2. Откройте папку `GoalManager-Windows-x64` и запустите `goal-manager.exe`. Библиотеки Qt и плагины поставляются рядом с приложением.
3. Нажмите **Новая цель**, укажите название и срок. Чтобы добавить шаг, откройте контекстное меню цели.

База и журнал приложения находятся в `%APPDATA%\goal-manager`. Для переноса на другой компьютер удобно воспользоваться меню **Файл**.

## Linux — установка из исходного архива

Архив `GoalManager-source.tar.gz` содержит исходный код и проект CMake. Для сборки нужны компилятор C++17, CMake 3.19 или новее и Qt 6.5 или новее с модулями Core, Widgets, Network, Sql и драйвером QSQLITE. Для запуска требуется графический сеанс.

Для Fedora установите инструменты и системные библиотеки:

```bash
sudo dnf install gcc-c++ cmake ninja-build qt6-qtbase-devel qt6-qtbase-gui qt6-qtbase
```

Из каталога с архивом выполните:

```bash
tar -xzf GoalManager-source.tar.gz
cd GoalManager
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
mkdir -p "$HOME/.local/bin"
install -m 755 build/goal-manager "$HOME/.local/bin/goal-manager"
"$HOME/.local/bin/goal-manager"
```

Для сборки из Git начните с каталога `goal-manager`, содержащего `CMakeLists.txt`. При использовании собственного комплекта Qt передайте CMake параметр `-DCMAKE_PREFIX_PATH=/путь/к/Qt/gcc_64` и установите плагины из того же комплекта. При сообщении о недоступном QSQLITE в Fedora найдите пакет драйвера командой `dnf provides '*/sqldrivers/libqsqlite.so'`.

## Демонстрационные данные

Файл `examples/demo-goals.json` содержит десять целей со шагами. Импорт проекта заменяет текущий список после подтверждения. Сохраните нужные записи через экспорт перед загрузкой примера.