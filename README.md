# PS Cloud

**Нативный homebrew-лаунчер для PlayStation 3: VK Cloud Gaming и Яндекс Игромир в одном приложении.**

[![Build](https://github.com/nespi4ka/pscloud/actions/workflows/build.yml/badge.svg)](https://github.com/nespi4ka/pscloud/actions/workflows/build.yml)
[![Release](https://img.shields.io/github/v/release/nespi4ka/pscloud)](https://github.com/nespi4ka/pscloud/releases/latest)
[![PS3](https://img.shields.io/badge/PlayStation-3-003791?logo=playstation&logoColor=white)](#)
[![PSL1GHT](https://img.shields.io/badge/PSL1GHT-homebrew-2F8CFF)](#)
[![License](https://img.shields.io/badge/license-MIT-3DDC97)](LICENSE)

![Главный экран PS Cloud](docs/screenshots/home.png)

## Что это

PS Cloud — приложение для PS3 (CFW/HEN), которое собирает два облачных игровых сервиса в один аккуратный интерфейс:

- **VK Cloud Gaming** — `https://cloud.vkplay.ru/`
- **Яндекс Игромир** — `https://igromir.yandex.ru/play/`

Приложение умеет:

- показывать состояние сети PS3 (Ethernet / Wi‑Fi, IP-адрес);
- проверять DNS и доступность TCP-порта 443 обоих сервисов;
- определять, запущен ли локальный веб-сервер **webMAN MOD**;
- отправлять выбранный URL в браузер PS3 через webMAN MOD (`/browser.ps3?<url>`);
- показывать QR-код для открытия сервиса на телефоне или ПК;
- объяснять ограничения сервисов прямо в экране «Справка».

## Важно: это лаунчер, а не стриминговый клиент

VK Cloud Gaming и Яндекс Игромир — облачные сервисы, которые работают в **современном браузере** с WebRTC и требуют:

- Chrome 109+ / Edge 109+ / Яндекс Браузер 23+ (для Игромира);
- Chrome / Edge / Safari (для VK Cloud Gaming);
- стабильное подключение (для Игромира — от 30 Мбит/с).

Штатный браузер PlayStation 3 этим требованиям **не соответствует**, поэтому полноценно играть в облаке прямо на PS3 нельзя. PS Cloud:

1. запускает браузер консоли с нужным адресом (если установлен webMAN MOD с включённым веб-сервером);
2. показывает QR-код, по которому сервис открывается на поддерживаемом устройстве — телефоне или ПК;
3. честно предупреждает об ограничении на экране справки.

Если вам нужен именно нативный стриминговый клиент, это отдельная большая задача (WebRTC, H.264/Opus, протоколы авторизации и ввода каждого сервиса). Для xCloud подобные проекты существуют — например, [GR33N](https://github.com/actuallyniaxx/GR33N), — но готового открытого клиента VK Cloud Gaming / Игромира для PS3 на момент создания приложения не было.

## Возможности

| Экран | Что показывает |
|---|---|
| Главный | Карточки VK Cloud Gaming и Яндекс Игромир, статус сети, статус webMAN, доступность сервисов |
| Сервис | Проверка сети, DNS, TCP 443 и webMAN, требования сервиса, QR-код, кнопка запуска |
| Справка | Как работает запуск, ограничения сервисов, запасной вариант с QR-кодом |
| Результат запуска | Подтверждение отправки команды или понятная ошибка, если webMAN не найден |

Дополнительно:

- интерфейс на русском языке, шрифт Golos Text (OFL) с кириллицей;
- рендеринг через Cairo + FreeType, вывод на экран через RSX (PSL1GHT);
- масштабирование под фактическое разрешение PS3 (480p / 576p / 720p / 1080p);
- управление DualShock 3: крестовина, левый стик, ✕, ○, △, □;
- корректный выход в XMB по ○ или через системное меню PS.

## Скриншоты

| | |
|---|---|
| ![Выбран Яндекс Игромир](docs/screenshots/home_yandex.png) | ![Страница VK Cloud Gaming](docs/screenshots/detail_vk.png) |
| ![Страница Яндекс Игромир](docs/screenshots/detail_yandex.png) | ![Справка](docs/screenshots/help.png) |
| ![Ошибка запуска без webMAN](docs/screenshots/launch_error.png) | ![Запуск браузера](docs/screenshots/launch_ok.png) |

Скриншоты сделаны тем же самым UI-кодом через PC-превью (`make preview`).

## Установка

1. Скачайте [`pscloud.pkg`](https://github.com/nespi4ka/pscloud/releases/latest/download/pscloud.pkg) со страницы [Releases](https://github.com/nespi4ka/pscloud/releases/latest).
2. Скопируйте файл на USB-накопитель (FAT32) или передайте на PS3 любым удобным способом.
3. Установите пакет через **Package Manager** (CFW) или **PS3HEN → Package Manager**.
4. Запустите **PS Cloud** из колонки **Игра** в XMB (категория `HG`).

Требования:

- PS3 с CFW или HEN (целевая прошивка — 3.55+, сборка под 4.xx CFW/HEN);
- **webMAN MOD** (полная версия) с включённым локальным веб-сервером на порту 80 (при необходимости приложение проверяет также порт 8080);
- подключение к сети;
- DualShock 3 / Sixaxis.

> Пакет `pscloud.pkg` — homebrew-пакет PSL1GHT (fake-signed / NPDRM), не подписан Sony. Устанавливайте только на консоль с CFW/HEN.

## Управление

| Кнопка | Главный экран | Экран сервиса | Справка / диалог |
|---|---|---|---|
| ← → или левый стик | Выбор сервиса | — | — |
| ✕ | Открыть сервис | Запустить в браузере PS3 / повторить | Закрыть / повторить |
| ○ | Выход в XMB | Назад | Закрыть / назад |
| △ | Справка | Справка | Закрыть |
| □ | Обновить проверки | Обновить проверки | — |
| Start | — | Запустить | — |

## Как происходит запуск

1. Приложение проверяет, отвечает ли локальный webMAN MOD (`HEAD /` на `127.0.0.1:80`, затем `127.0.0.1:8080`).
2. По нажатию «Запустить в браузере PS3» отправляется запрос:

   ```http
   GET /browser.ps3?https://cloud.vkplay.ru/ HTTP/1.0
   Host: 127.0.0.1
   ```

3. webMAN MOD вызывает `game_plugin->wakeupWithGameExit(url, 1)`: игра закрывается, XMB открывает браузер с переданным адресом.
4. Если webMAN не найден или не принял команду, приложение показывает диалог с объяснением и предлагает QR-код для телефона/ПК.

## Сборка из исходников

Нужен [ps3dev](https://github.com/ps3dev/ps3dev) (toolchain + PSL1GHT + portlibs с Cairo/FreeType). В репозитории проверена сборка с `nightly-2026-12-18`.

```bash
export PS3DEV=/usr/local/ps3dev
export PSL1GHT=$PS3DEV
export PATH=$PATH:$PS3DEV/bin:$PS3DEV/ppu/bin:$PS3DEV/spu/bin

make -j$(nproc)   # pscloud.elf, pscloud.self, pscloud.fake.self
make pkg          # pscloud.pkg и pscloud.gnpdrm.pkg
```

На реальной консоли запуск не проверялся. Сборка и упаковка проходят успешно; приложение проверено в эмуляторе **RPCS3 0.0.44** (Vulkan, прошивка 4.93): интерфейс отображается, первый кадр рисуется сразу, переключение экранов работает без задержек.

### Как устроен быстрый рендеринг

Полноэкранные градиенты и карточки на PS3 PPU слишком медленные для перерисовки каждый кадр. Поэтому статические экраны заранее рендерятся в 1280×720 (`make assets`) и встраиваются в бинарник как big-endian XRGB. Во время работы приложение копирует нужный экран в буфер и дорисовывает Cairo только «живые» элементы (верхние плашки, статусы сервисов, строки проверки). Кадр перерисовывается только при изменении состояния.

### PC-превью и генерация ассетов

Полный Cairo-интерфейс (`source/ui_static.c`) и облегчённый рантайм (`source/ui.c`) можно собрать под Linux с Cairo и FreeType:

```bash
sudo apt-get install build-essential libcairo2-dev libfreetype-dev pkg-config
make preview                      # полные превью экранов -> build-preview/*.png
make assets                       # пересобрать data/ui_*.raw и docs/bake/*.png
bash tools/build_runtime_preview.sh  # проверить рантайм поверх data/ui_*.raw
```

### CI и релизы

GitHub Actions (`.github/workflows/build.yml`):

- собирает `pscloud.pkg`, `pscloud.self`, `pscloud.fake.self` и `SHA256SUMS.txt`;
- публикует артефакт сборки;
- при пуше тега вида `v*` создаёт GitHub Release и прикрепляет к нему файлы.

## Структура репозитория

```text
source/          main.c, ui.c (быстрый рантайм), ui_static.c (полный Cairo-UI для превью),
                 net.c, rsx.c, font.c, services.c, bake_assets.c, pc_preview.c
include/         app.h, font.h, rsx.h, qr_data.h
data/            Golos Text (400–800) + готовые экраны ui_*.raw (1280×720 XRGB)
pkgfiles/        ICON0.PNG, PIC0.PNG, PIC1.PNG для XMB
tools/           gen_qr.py, gen_xmb.py, build_preview.sh, bake_assets.sh,
                 build_runtime_preview.sh
docs/screenshots/ превью интерфейса
docs/bake/       PNG-версии встроенных экранов
sfo.xml          PARAM.SFO (категория HG — колонка «Игра»)
Makefile         сборка PSL1GHT и пакета
.github/         workflow сборки и релиза
```

## Частые проблемы

**Ошибка 80028F11 «Неподдерживаемая игра».** Она была в версии 1.0.0 из-за категории `CB` в `PARAM.SFO`: стандартный XMB не запускает такие пакеты без патчей. Начиная с версии **1.0.1** категория изменена на `HG`, приложение появляется в колонке **«Игра»**.

**Чёрный экран после запуска.** Версия 1.0.1 рисовала весь интерфейс программным Cairo каждый кадр; на PS3 PPU это занимало слишком много времени, и до первого кадра дело могло не доходить. В версии **1.0.2** статические экраны встроены как готовые изображения, перерисовываются только статусы и только при изменении состояния. Установите `pscloud.pkg` из релиза 1.0.2 (можно поверх старой версии), запускайте из колонки «Игра».

**Не реагирует геймпад.** Исправлено в 1.0.2: `ioPadGetData()` возвращает данные только в момент изменения, и раньше состояние кнопок терялось между кадрами. Используйте версию 1.0.2 или новее.

**webMAN не найден.** Проверьте, что установлен полный webMAN MOD, включён локальный веб-сервер (порт 80) и приложение запущено на CFW/HEN. Без webMAN останется только QR-код.

## Проверка и ограничения

- Сборка `pscloud.pkg` проверена с ps3dev `nightly-2026-12-18` (GCC 13.2.0, PSL1GHT, Cairo, FreeType).
- Версия 1.0.1: исправлен запуск на CFW/HEN (категория `HG`).
- Версия 1.0.2: исправлены чёрный экран (кэшированные экраны + перерисовка по событию), вывод 720p и чтение геймпада.
- Приложение проверено в RPCS3 0.0.44 (Vulkan, прошивка 4.93): главный экран отображается, первый кадр появляется сразу после запуска; UI также проверен рендерингом в 1280×720 и 1920×1080 на PC-превью.
- На реальной PS3 приложение не запускалось автоматически; возможны особенности конкретной сборки webMAN MOD или прошивки.
- Запуск возможен только при установленном webMAN MOD с локальным веб-сервером. Без него доступен только QR-код.
- Адреса сервисов и требования взяты с официальных страниц на декабрь 2026 года и могут измениться.
- Приложение не заменяет браузер: оно только открывает нужный сайт в браузере PS3.

## Лицензии и благодарности

- Код PS Cloud — [MIT](LICENSE).
- Шрифт **Golos Text** — SIL Open Font License 1.1, см. [LICENSES/OFL-GolosText.txt](LICENSES/OFL-GolosText.txt).
- [PSL1GHT](https://github.com/ps3dev/PSL1GHT) — MIT.
- [Cairo](https://www.cairographics.org/), [FreeType](https://freetype.org/), [Pixman](https://pixman.org/), [libpng](http://www.libpng.org/), [zlib](https://zlib.net/) — их соответствующие лицензии.
- Идея и технические детали запуска браузера через webMAN MOD — [webMAN MOD](https://github.com/aldostools/webMAN-MOD).

PS Cloud — неофициальный проект. Он не связан с VK, Яндексом, Sony Interactive Entertainment или командой webMAN MOD. VK Cloud Gaming, VK Play, Яндекс Игромир, PlayStation и PS3 — товарные знаки их правообладателей.
