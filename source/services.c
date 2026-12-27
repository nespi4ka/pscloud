#include "app.h"
#include "qr_data.h"

const ServiceDef g_services[SVC_COUNT] = {
    {
        "VK Cloud Gaming",
        "VK CLOUD",
        "cloud.vkplay.ru",
        "https://cloud.vkplay.ru/",
        "Игры для ПК в облаке VK Play — без мощного железа, в браузере и на мобильных.",
        "Облачный гейминг VK Play: запускайте игры из каталога и собственной библиотеки на удалённом ПК.",
        { "Chrome, Edge, Safari", "WebRTC и H.264", "ПК, macOS, Android" },
        "Встроенный браузер PS3 не поддерживается сервисом.",
        0.184, 0.549, 1.000,   /* #2F8CFF */
        0.035, 0.353, 1.000,   /* #095AFF */
        qr_vk,
        QR_VK_SIZE
    },
    {
        "Яндекс Игромир",
        "ИГРОМИР",
        "igromir.yandex.ru",
        "https://igromir.yandex.ru/play/",
        "Облачный гейминг Яндекса: игры из Steam, Epic Games и Леста Игр — без загрузки.",
        "Игромир запускает игры из ваших библиотек Steam, Epic Games Store и Леста Игр на удалённой станции.",
        { "Chrome 109+, Edge 109+", "WebRTC и H.264", "Сеть от 30 Мбит/с" },
        "Нужен современный браузер; встроенный браузер PS3 не подходит.",
        1.000, 0.294, 0.239,   /* #FF4B3D */
        0.949, 0.129, 0.329,   /* #F22154 */
        qr_yandex,
        QR_YANDEX_SIZE
    }
};
