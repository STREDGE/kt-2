# Realm Mobile

Кооперативный пиксельный шутер с видом сверху (2.5D) для Android на собственном движке (C++17, OpenGL ES 3.0, AAudio).

- 4 класса: маг, стрелок, рыцарь, жрица — у каждого своё оружие и умение.
- Остров с зонами сложности от пляжа к центру, 9 видов монстров и босс «Король пепла» в цитадели.
- Добыча в мешках, предметы 7 уровней, опыт и уровни до 20, вечная смерть героя.
- Особый лук с двойным выстрелом (UT): две пробивающие стрелы под ±4,5°, залпы ×1,25, +7% опыта. Падает с Владыки тернов.
- Игра вдвоём: один создаёт игру, второй подключается по IP (локальная сеть или Tailscale, порт UDP 27015).

## Управление на планшете

Левый стик — ходьба. Правая половина экрана — прицел и стрельба (просто удерживать палец — стреляет по ближайшему врагу).
Кнопки: умение, зелья здоровья и магии, сумка, поворот камеры.

## Сборка

Компьютер (Linux): `sudo apt install libsdl2-dev libgles-dev`, затем `cmake -S . -B build -G Ninja && ninja -C build && ./build/realm`.
Клавиатура: WASD, мышь — прицел и огонь, пробел — умение, 1/2 — зелья, Q/E — поворот камеры, I — сумка.

APK: нужны Android SDK (platform 35, NDK, CMake 3.22.1), JDK 17+ и Gradle 8.10 — `gradle -p android assembleRelease`.
Демо-сборка, где новый стрелок сразу получает лук с двойным выстрелом: `gradle -p android assembleRelease -PdemoBow=ON` (на компьютере — флаг `--bow`).

## Графика

Мешки добычи берутся из `art/loot_bags.png` (7 ячеек по 32×32). Лук Coral Bow и его стрела — `art/reef_bow.png` и `art/reef_arrow.png` (32×32), наброски лежат в `art/concepts/`. Лук с двойным выстрелом и его стрела — `art/double_shot_bow.png` и `art/double_shot_arrow.png`. Категории мешков, их приоритет и все шансы выпадения — в конце `src/game/content.cpp` (`itemLootCat`, `lootTable`). После правки картинки пересоберите её данные: `python3 tools/png_to_inc.py art/loot_bags.png src/game/loot_bags.inc kLootBags` (для лука — `art/reef_bow.png src/game/reef_bow.inc kReefBow`, для стрелы — `art/reef_arrow.png src/game/reef_arrow.inc kReefArrow`).
