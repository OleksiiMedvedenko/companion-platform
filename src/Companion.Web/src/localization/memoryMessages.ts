import type { Locale } from "./messages.ts";

const en = {
    title: "What CoCo remembers",
    on: "Remember things about me",
    hint: "CoCo keeps short facts that you say yourself: name, family, tastes, plans. They stay in a file on this computer. Conversations are not stored.",
    empty: "Nothing yet.", said: "You said", pending: "Private. Remember this?", confirm: "Remember", forget: "Forget",
    forgetAll: "Forget everything", sure: "Delete all facts for good?", yes: "Yes, delete", no: "Keep", save: "Save a copy",
    missing: "Memory unavailable. Start the updated host.", failed: "That did not work. Nothing was changed.",
    session: "The open conversation keeps its text until you clear the session.",
};
export type MemoryMessages = typeof en;
const pl: MemoryMessages = {
    title: "Co pamięta CoCo",
    on: "Zapamiętuj informacje o mnie",
    hint: "CoCo zapisuje krótkie fakty, które sam podajesz: imię, rodzina, upodobania, plany. Zostają w pliku na tym komputerze. Rozmowy nie są zapisywane.",
    empty: "Na razie nic.", said: "Twoje słowa", pending: "Prywatne. Zapamiętać?", confirm: "Zapamiętaj", forget: "Zapomnij",
    forgetAll: "Zapomnij wszystko", sure: "Usunąć na stałe wszystkie fakty?", yes: "Tak, usuń", no: "Zostaw", save: "Zapisz kopię",
    missing: "Pamięć niedostępna. Uruchom zaktualizowany host.", failed: "Nie udało się. Nic się nie zmieniło.",
    session: "Otwarta rozmowa zachowuje tekst, dopóki nie wyczyścisz sesji.",
};
const uk: MemoryMessages = {
    title: "Що пам’ятає CoCo",
    on: "Запам’ятовувати про мене",
    hint: "CoCo записує короткі факти, які ти кажеш сам: ім’я, родина, смаки, плани. Вони лежать у файлі на цьому комп’ютері. Самі розмови не зберігаються.",
    empty: "Поки що нічого.", said: "Твої слова", pending: "Особисте. Запам’ятати?", confirm: "Запам’ятати", forget: "Забути",
    forgetAll: "Забути все", sure: "Видалити всі факти назавжди?", yes: "Так, видалити", no: "Залишити", save: "Зберегти копію",
    missing: "Пам’ять недоступна. Запусти оновлений хост.", failed: "Не вийшло. Нічого не змінено.",
    session: "Відкрита розмова зберігає текст, доки не очистиш сесію.",
};
export const memoryMessages: Record<Locale, MemoryMessages> = { "en-US": en, "pl-PL": pl, "uk-UA": uk };
