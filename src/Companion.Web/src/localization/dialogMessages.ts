import type { Locale } from "./messages.ts";

const en = {
    title: "Conversation", hint: "Local test provider · text only · no AI memory or voice",
    language: "Reply language", auto: "Automatic", tutor: "Practice language", none: "Off",
    humor: "Allow playful replies", placeholder: "Write a message…", send: "Send", cancel: "Cancel",
    clear: "Clear session", thinking: "Waiting for reply…", idle: "Ready", cancelled: "Turn cancelled.",
    failed: "No confirmed reply. Try again manually.", suppressed: "Reply suppressed by output policy.",
    busy: "Provider busy. Try again manually.", blocked: "Dialogue unavailable while offline, muted or stopped.",
    empty: "Try: Hello, how are you? / Cześć, jak się masz? / Привіт, як справи?",
    you: "You", companion: "Companion", fallback: "Fallback reply", locale: "Last reliable language",
    profile: "Personality profile", profileHint: "Host configuration (read-only). Changes to the per-turn controls are not saved to the profile.",
    profileMissing: "Profile unavailable. Start the updated host.", refresh: "Refresh profile",
    defaultLocale: "Default language", explicit: "Explicit selection", detected: "Detected", previous: "Previous reliable language",
    default: "Profile default", tutorSource: "Tutor target", local: "Session-only transcript · up to 30 turns · no history sent",
    friendliness: "Friendliness", care: "Care", grumpiness: "Grumpiness", selfIrony: "Self-irony",
    sarcasm: "Sarcasm", curiosity: "Curiosity", initiative: "Initiative", talkativeness: "Talkativeness", playfulness: "Playfulness", humorTrait: "Humor",
};
export type DialogMessages = typeof en;
const pl: DialogMessages = {
    title: "Rozmowa", hint: "Lokalny dostawca testowy · tylko tekst · bez pamięci AI i głosu",
    language: "Język odpowiedzi", auto: "Automatyczny", tutor: "Język nauki", none: "Wyłączony",
    humor: "Zezwalaj na żartobliwe odpowiedzi", placeholder: "Napisz wiadomość…", send: "Wyślij", cancel: "Anuluj",
    clear: "Wyczyść sesję", thinking: "Oczekiwanie na odpowiedź…", idle: "Gotowy", cancelled: "Anulowano rozmowę.",
    failed: "Brak potwierdzonej odpowiedzi. Spróbuj ponownie ręcznie.", suppressed: "Odpowiedź zablokowana przez politykę wyjścia.",
    busy: "Dostawca zajęty. Spróbuj ponownie ręcznie.", blocked: "Rozmowa niedostępna bez połączenia, podczas wyciszenia lub zatrzymania.",
    empty: "Spróbuj: Hello, how are you? / Cześć, jak się masz? / Привіт, як справи?",
    you: "Ty", companion: "Companion", fallback: "Odpowiedź awaryjna", locale: "Ostatni wiarygodny język",
    profile: "Profil osobowości", profileHint: "Konfiguracja hosta (tylko odczyt). Ustawienia rozmowy nie zmieniają profilu.",
    profileMissing: "Profil niedostępny. Uruchom zaktualizowany host.", refresh: "Odśwież profil",
    defaultLocale: "Język domyślny", explicit: "Wybór ręczny", detected: "Wykryty", previous: "Poprzedni wiarygodny język",
    default: "Domyślny profil", tutorSource: "Język nauki", local: "Historia tylko w sesji · do 30 tur · bez wysyłania historii",
    friendliness: "Przyjazność", care: "Troska", grumpiness: "Marudność", selfIrony: "Autoironia",
    sarcasm: "Sarkazm", curiosity: "Ciekawość", initiative: "Inicjatywa", talkativeness: "Rozmowność", playfulness: "Zabawowość", humorTrait: "Humor",
};
const uk: DialogMessages = {
    title: "Розмова", hint: "Локальний тестовий провайдер · лише текст · без пам’яті ШІ та голосу",
    language: "Мова відповіді", auto: "Автоматично", tutor: "Мова навчання", none: "Вимкнено",
    humor: "Дозволити жарти", placeholder: "Напиши повідомлення…", send: "Надіслати", cancel: "Скасувати",
    clear: "Очистити сесію", thinking: "Очікування відповіді…", idle: "Готовий", cancelled: "Розмову скасовано.",
    failed: "Немає підтвердженої відповіді. Спробуй ще раз вручну.", suppressed: "Відповідь заблокована політикою виводу.",
    busy: "Провайдер зайнятий. Спробуй ще раз вручну.", blocked: "Розмова недоступна без з’єднання, у тихому режимі або після зупинки.",
    empty: "Спробуй: Hello, how are you? / Cześć, jak się masz? / Привіт, як справи?",
    you: "Ти", companion: "Companion", fallback: "Резервна відповідь", locale: "Остання достовірна мова",
    profile: "Профіль особистості", profileHint: "Конфігурація хоста (лише читання). Налаштування розмови не змінюють профіль.",
    profileMissing: "Профіль недоступний. Запусти оновлений хост.", refresh: "Оновити профіль",
    defaultLocale: "Мова за замовчуванням", explicit: "Ручний вибір", detected: "Визначено", previous: "Попередня достовірна мова",
    default: "Типовий профіль", tutorSource: "Мова навчання", local: "Історія лише в сесії · до 30 обмінів · історія не надсилається",
    friendliness: "Дружелюбність", care: "Турбота", grumpiness: "Сварливість", selfIrony: "Самоіронія",
    sarcasm: "Сарказм", curiosity: "Допитливість", initiative: "Ініціативність", talkativeness: "Балакучість", playfulness: "Грайливість", humorTrait: "Гумор",
};
export const dialogMessages: Record<Locale, DialogMessages> = { "en-US": en, "pl-PL": pl, "uk-UA": uk };
