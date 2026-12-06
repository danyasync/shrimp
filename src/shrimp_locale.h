#pragma once
#include <windows.h>
#include <string>
#include <string_view>

namespace shrimp {
    inline bool russian{};

    inline constexpr struct Translation {
        const char* english;
        const char* ru;
    } translations[]{
        {"Visuals", "Визуалы"},
        {"Aim", "Наведение"},
        {"Map", "Карта"},
        {"Enemy", "Враги"},
        {"Ally", "Союзники"},
        {"World", "Мир"},
        {"Settings", "Настройки"},
        {"Search", "Поиск"},
        {"No results", "Ничего не найдено"},
        {"Language", "Язык"},
        {"Menu Opacity", "Непрозрачность"},
        {"More", "Дополнительно"},
        {"Config", "Конфиг"},
        {"Copy config", "Копировать конфиг"},
        {"Paste config", "Вставить конфиг"},
        {"Import", "Импортировать"},
        {"Share all settings. Paste a config, then click Import.",
         "Передайте свои настройки другу. Вставьте конфиг и нажмите «Импортировать»."},
        {"Copy your settings or paste a shared config.", "Скопируйте свои настройки или вставьте полученный конфиг."},
        {"Copied. Send this text to your friend.", "Скопировано. Отправьте этот текст другу."},
        {"Could not copy. Please try again.", "Не удалось скопировать. Попробуйте ещё раз."},
        {"Config pasted. Click Import to apply.", "Конфиг вставлен. Нажмите «Импортировать» для применения."},
        {"Config applied. Your settings will be saved.", "Конфиг применён. Настройки сохранятся автоматически."},
        {"Invalid config. Settings were not changed.", "Некорректный конфиг. Настройки не изменены."},
        {"Config is incomplete. Copy the entire text.", "Конфиг неполный. Скопируйте текст целиком."},
        {"Unsupported config format.", "Этот формат конфига не поддерживается."},
        {"Clipboard is busy. Please try again.", "Буфер обмена занят. Попробуйте ещё раз."},
        {"Clipboard has no config text.", "В буфере обмена нет текста конфига."},
        {"Config is too large.", "Конфиг слишком большой."},
        {"Insert · menu", "Insert · меню"},
        {"Stop visuals", "Отключить визуалы"},
        {"Silent Aim", "Скрытое наведение"},
        {"Soon", "Скоро"},
        {"Visuals off · F8", "Визуалы выкл. · F8"},
        {"General", "Основное"},
        {"Bind", "Клавиша"},
        {"None", "Нет"},
        {"Humanizer", "Хьюманайзер"},
        {"Only Yaw", "Только по горизонтали"},
        {"PSilent FOV", "Угол PSilent"},
        {"PSilent Hitchance", "Шанс PSilent"},
        {"PSilent Cars Hitchance", "Шанс PSilent в машинах"},
        {"Chance to apply PSilent to players in vehicles.\nReplaces the general hitchance; weapon spread still applies.",
         "Вероятность применения PSilent к игрокам в машинах.\nЗаменяет общий шанс; разброс оружия сохраняется."},
        {"Enable Silent Aim and uncheck Cars in Ignore to adjust.",
         "Включите Silent Aim и снимите «В машинах» в «Пропускать»."},
        {"FOV Settings", "Настройки FOV"},
        {"Render FOV", "Показывать FOV"},
        {"FOV Color", "Цвет FOV"},
        {"Bones", "Кости"},
        {"Head", "Голова"},
        {"Body", "Корпус"},
        {"Arms", "Руки"},
        {"Legs", "Ноги"},
        {"Targets", "Цели"},
        {"Civilian", "Гражданские"},
        {"Robs", "Грабители"},
        {"Police", "Полиция"},
        {"Auto Fire", "Автоогонь"},
        {"Ignore", "Пропускать"},
        {"Knock", "В нокауте"},
        {"Invulnerable", "Неуязвимые"},
        {"Clan Members", "Соклановцы"},
        {"Target Selection", "Приоритет цели"},
        {"Minimal FOV", "По углу"},
        {"Minimal Distance", "По расстоянию"},
        {"Minimal Health", "По здоровью"},
        {"Minimal Health %", "По доле здоровья"},
        {"Lock Target", "Удерживать цель"},
        {"Hold to aim. Escape cancels; Delete removes the bind.",
         "Удерживайте для наведения. Escape отменяет выбор, Delete снимает назначение."},
        {"Chance to apply PSilent to a shot; weapon spread still applies.",
         "Вероятность применения PSilent к выстрелу. Разброс оружия сохраняется."},
        {"Keep at least one bone group selected.", "Должна быть выбрана хотя бы одна группа."},
        {"Select this group to set its share.", "Выберите группу, чтобы задать её долю."},
        {"One selected group always receives 100%.", "У единственной выбранной группы доля всегда равна 100%."},
        {"Other selected groups adjust automatically. 0% excludes this group.\nUnavailable areas are skipped.",
         "Доли остальных групп пересчитываются автоматически. 0% исключает группу.\nНедоступные области пропускаются."},
        {"Enabled", "Включено"},
        {"Main", "Основное"},
        {"Max Distance", "Макс. дистанция"},
        {"Chams", "Подсветка"},
        {"Through walls", "Сквозь стены"},
        {"Visibility colors", "Цвета видимости"},
        {"Visible", "Видимые части"},
        {"Hidden", "За препятствием"},
        {"Carried value", "Стоимость при себе"},
        {"Text size", "Размер текста"},
        {"%.0f px", "%.0f пкс"},
        {"— = inventory unavailable", "— = нет данных инвентаря"},
        {"Cash, inventory and equipment. Unavailable totals are shown as —.",
         "Наличные, инвентарь и экипировка. Если полной суммы нет, отображается —."},
        {"Miscellaneous", "Разное"},
        {"Instant loot", "Мгновенный обыск"},
        {"Item rarities", "Редкости предметов"},
        {"Choose rarities and cash. Reopen the container to start a new collection.",
         "Выберите редкости и деньги. Для нового сбора заново откройте контейнер."},
        {"Cash is collected independently of item rarity.", "Деньги собираются независимо от редкости предметов."},
        {"Omni Sprint", "Спринт во все стороны"},
        {"Auto Sprint", "Автоспринт"},
        {"Automatically sprint while moving.\nWhen disabled, use the game's sprint control.",
         "Автоматически включает спринт при движении.\nЕсли выключено, используйте обычное управление спринтом в игре."},
        {"Cars", "В машинах"},
        {"Group", "Группа"},
        {"Overlay appearance", "Оформление ESP"},
        {"Icons", "Иконки"},
        {"Text", "Текст"},
        {"Player labels", "Подписи игроков"},
        {"Ally labels", "Подписи союзников"},
        {"Player carried value", "Стоимость игроков"},
        {"Ally carried value", "Стоимость союзников"},
        {"Loot containers", "Контейнеры лута"},
        {"Base containers", "Контейнеры баз"},
        {"Icon size", "Размер иконок"},
        {"Player icon size", "Размер иконок игроков"},
        {"Minimap · Big map", "Миникарта · Большая карта"},
        {"Rarity colors", "Цвета редкости"},
        {"Live preview", "Предпросмотр изменений"},
        {"Reset this style", "Сбросить оформление"},
        {"No rarity", "Без редкости"},
        {"Miscellaneous > Overlay appearance", "Разное > Оформление ESP"},
        {"Clan icon overrides role and group.", "Иконка клана имеет приоритет над ролью и группой."},
        {"Use the gear to customize a category.", "Нажмите шестерёнку для настройки категории."},
        {"Choose a color to use a custom tint.", "Выбор своего цвета отключает цвет по редкости."},
        {"World · Big map · Minimap", "Мир · Большая карта · Миникарта"},
        {"Teammate", "Союзник"},
        {"Sedan", "Седан"},
        {"Rifle", "Винтовка"},
        {"Door · Locked", "Дверь · Заперта"},
        {"Storage", "Хранилище"},
        {"Health fill", "Заливка по здоровью"},
        {"Box", "Рамка"},
        {"Off", "Выкл."},
        {"Full", "Полная"},
        {"Corners", "Уголки"},
        {"Skeleton", "Скелет"},
        {"Labels", "Подписи"},
        {"Color", "Цвет"},
        {"Name", "Имя"},
        {"Distance", "Дистанция"},
        {"Weapon", "Оружие"},
        {"Health", "Здоровье"},
        {"Health Bar", "Полоса HP"},
        {"Players", "Игроки"},
        {"Player", "Игрок"},
        {"Vehicles", "Транспорт"},
        {"Vehicle", "Транспорт"},
        {"Speed", "Скорость"},
        {"Preview", "Предпросмотр"},
        {"Preview HP", "HP в превью"},
        {"Waiting for game model", "Ожидание модели из игры"},
        {"Unarmed", "Без оружия"},
        {"Loot", "Добыча"},
        {"Loot data", "Данные добычи"},
        {"Loot types", "Виды добычи"},
        {"Type", "Тип"},
        {"Rarity", "Редкость"},
        {"Value", "Стоимость"},
        {"State", "Состояние"},
        {"Ground items", "Предметы на земле"},
        {"Cargo", "Груз"},
        {"Loot spots", "Места добычи"},
        {"Containers", "Контейнеры"},
        {"Cash", "Наличные"},
        {"Dropped bags", "Выпавшие сумки"},
        {"Loot spot", "Место добычи"},
        {"Container", "Контейнер"},
        {"Dropped bag", "Выпавшая сумка"},
        {"Bag", "Сумка"},
        {"Empty", "Пусто"},
        {"Available", "Доступно"},
        {"Drop Cop Bag", "Сумка полицейского"},
        {"Drop Rob Bag", "Сумка бандита"},
        {"Drop Civilian Bag", "Сумка гражданского"},
        {"Inventory Values", "Цены в инвентаре"},
        {"NoFlash", "Без ослепления"},
        {"NoSmoke", "Без дыма"},
        {"Hides the flashbang visual effect.", "Скрывает визуальный эффект светошумовой гранаты."},
        {"Hides smoke clouds and the smoke screen effect.", "Скрывает облака дыма и эффект дымовой завесы."},
        {"Shows the sell value at the top right of revealed inventory items.",
         "Показывает стоимость продажи в правом верхнем углу раскрытых предметов инвентаря."},
        {"Auto Loot", "Автосбор лута"},
        {"Names in lockers", "Имена в шкафчиках"},
        {"Collects items once per opened container. Keeps it open and leaves returned items in place.",
         "Собирает вещи один раз за открытие контейнера. Оставляет окно открытым и не забирает возвращённые предметы."},
        {"Keeps the name after an observed locker entry. Clears on exit.",
         "Сохраняет имя после замеченного входа в шкафчик. Убирает метку при выходе."},
        {"Min. rarity", "Мин. редкость"},
        {"All", "Любая"},
        {"Common", "Обычная"},
        {"Uncommon", "Необычная"},
        {"Epic", "Эпическая"},
        {"Legendary", "Легендарная"},
        {"Exotic", "Экзотическая"},
        {"Minimap", "Миникарта"},
        {"Big map", "Большая карта"},
        {"Bases", "Базы"},
        {"Base information", "Информация о базах"},
        {"Owner and buildings", "Владелец и постройки"},
        {"Defenses and doors", "Защита и двери"},
        {"Money laundering", "Отмывание денег"},
        {"Owner", "Владелец"},
        {"Plot", "Участок"},
        {"Building", "Постройка"},
        {"Door", "Дверь"},
        {"Defense", "Защита"},
        {"Closed", "Закрыто"},
        {"Open", "Открыто"},
        {"Raided", "Разграблено"},
        {"Partly raided", "Частично разграблено"},
        {"Intact", "Не повреждено"},
        {"Security panel", "Панель охраны"},
        {"Alarm", "Сигнализация"},
        {"Hacked", "Взломано"},
        {"Triggered", "Тревога"},
        {"Active", "Активно"},
        {"Inactive", "Неактивно"},
        {"Cable broken", "Кабель повреждён"},
        {"Dirty", "Грязные деньги"},
        {"Clean", "Чистые деньги"},
        {"%.0f m", "%.0f м"},
        {"%.0f km/h", "%.0f км/ч"},
        {" · %.0f m", " · %.0f м"}};

    inline const char* Tr(const char* text) {
        if (russian)
            for (const auto& entry : translations)
                if (std::string_view(text) == entry.english)
                    return entry.ru;
        return text;
    }

    inline std::string LocalizedPath(std::string_view path) {
        std::string result;
        size_t start = 0;
        while (start < path.size()) {
            const auto end = path.find(" · ", start);
            const std::string part(path.substr(start, end == std::string_view::npos ? end : end - start));
            result += Tr(part.c_str());
            if (end == std::string_view::npos)
                break;
            result += " · ";
            start = end + 4;
        }
        return result;
    }

    inline std::string FoldSearch(const std::string& text) {
        if (text.empty() || text.size() > 32768)
            return text;
        const int size = static_cast<int>(text.size());
        const int count = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, text.data(), size, nullptr, 0);
        if (count <= 0)
            return text;
        std::wstring wide(static_cast<size_t>(count), L'\0'), folded(static_cast<size_t>(count), L'\0');
        MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, text.data(), size, wide.data(), count);
        if (!LCMapStringEx(
                LOCALE_NAME_INVARIANT, LCMAP_LOWERCASE, wide.data(), count, folded.data(), count, nullptr, nullptr, 0))
            return text;
        const int bytes = WideCharToMultiByte(CP_UTF8, 0, folded.data(), count, nullptr, 0, nullptr, nullptr);
        if (bytes <= 0)
            return text;
        std::string result(static_cast<size_t>(bytes), '\0');
        WideCharToMultiByte(CP_UTF8, 0, folded.data(), count, result.data(), bytes, nullptr, nullptr);
        return result;
    }
}
