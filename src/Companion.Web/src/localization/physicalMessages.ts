import type { Locale } from "./messages";

const en = {
    tab: "Physical KoKo", title: "Physical KoKo", hint: "H2.9 firmware · H2.11 LCD reactions", extendedHint: "H2.12+ firmware · physical expressions",
    expressionTitle: "Physical expression test", expressionHelp: "Select a pose after arming. H2.13 holds it for up to 5 s with a smooth return; H2.12 uses 2 s.",
    expressionUnavailable: "Requires H2.12 expression firmware. The current robot can still greet and react to taps.",
    lastExpression: "Last expression", awaitingAck: "Awaiting device ACK", canceled: "Canceled",
    checking: "Checking gateway…", unavailable: "Gateway unavailable", disabled: "Physical controls disabled",
    disconnected: "Robot disconnected", connected: "Robot connected", armed: "Armed", disarmed: "Disarmed",
    muted: "Muted", unmuted: "Unmuted", taps: "LCD taps", reactions: "Applied LCD reactions", heap: "Free heap", psram: "Free PSRAM",
    ack: "Last display ACK in this session", none: "—", arm: "Arm display", greet: "Greet", stop: "Stop robot output",
    accepted: "Request accepted; check device status and display ACK.", refused: "Request refused. Check connection and control state.",
    unknown: "Request not confirmed. Check status before trying again; use the physical hold to stop if needed.",
    pending: "Sending request…", help: "Start Studio with Start-KoKoStudio.ps1 and pair KoKo via USB. No Wi-Fi password needed.",
    safety: "Only display controls. Short taps while armed can trigger a blush. Rapid or disarmed taps are counted without additional reactions. Hold the physical LCD for two seconds to stop radio. Switching views does not stop the robot.",
    applied: "Applied", rejected: "Rejected", expired: "Expired", duplicate: "Duplicate",
};
const pl: typeof en = {
    tab: "Fizyczny KoKo", title: "Fizyczny KoKo", hint: "Firmware H2.9 · reakcje LCD H2.11", extendedHint: "Firmware H2.12+ · fizyczna mimika",
    expressionTitle: "Test fizycznej mimiki", expressionHelp: "Po aktywacji wybierz minę. H2.13: do 5 s z płynnym powrotem; H2.12: 2 s.",
    expressionUnavailable: "Wymaga firmware H2.12. Robot nadal może witać i reagować na dotknięcia.",
    lastExpression: "Ostatnia mina", awaitingAck: "Oczekiwanie na ACK", canceled: "Anulowano",
    checking: "Sprawdzanie bramy…", unavailable: "Brama niedostępna", disabled: "Sterowanie fizyczne wyłączone",
    disconnected: "Robot odłączony", connected: "Robot połączony", armed: "Aktywny", disarmed: "Nieaktywny",
    muted: "Wyciszony", unmuted: "Niewyciszony", taps: "Dotknięcia LCD", reactions: "Wykonane reakcje LCD", heap: "Wolna pamięć heap", psram: "Wolna PSRAM",
    ack: "Ostatnie ACK ekranu w tej sesji", none: "—", arm: "Aktywuj ekran", greet: "Przywitaj", stop: "Zatrzymaj reakcje robota",
    accepted: "Żądanie przyjęte; sprawdź stan i ACK ekranu.", refused: "Żądanie odrzucone. Sprawdź połączenie i stan sterowania.",
    unknown: "Brak potwierdzenia. Przed ponowieniem sprawdź stan; w razie potrzeby przytrzymaj fizyczny ekran, aby zatrzymać.",
    pending: "Wysyłanie żądania…", help: "Uruchom Studio przez Start-KoKoStudio.ps1 i sparuj KoKo przez USB. Hasło Wi-Fi nie jest potrzebne.",
    safety: "Tylko ekran. Krótkie dotknięcie aktywnego LCD może wywołać rumieniec. Szybkie dotknięcia lub dotknięcia w stanie nieaktywnym są liczone bez dodatkowych reakcji. Przytrzymaj fizyczny LCD dwie sekundy, aby zatrzymać radio. Zmiana widoku nie zatrzymuje robota.",
    applied: "Zastosowano", rejected: "Odrzucono", expired: "Wygasło", duplicate: "Duplikat",
};
const uk: typeof en = {
    tab: "Фізичний KoKo", title: "Фізичний KoKo", hint: "Прошивка H2.9 · реакції LCD H2.11", extendedHint: "Прошивка H2.12+ · фізична міміка",
    expressionTitle: "Тест фізичної міміки", expressionHelp: "Після активації вибери вираз. H2.13: до 5 с із плавним поверненням; H2.12: 2 с.",
    expressionUnavailable: "Потрібна прошивка H2.12. Робот і далі може вітатися та реагувати на дотики.",
    lastExpression: "Останній вираз", awaitingAck: "Очікування ACK робота", canceled: "Скасовано",
    checking: "Перевірка шлюзу…", unavailable: "Шлюз недоступний", disabled: "Фізичне керування вимкнено",
    disconnected: "Робот від’єднаний", connected: "Робот підключений", armed: "Активний", disarmed: "Неактивний",
    muted: "Без звуку", unmuted: "Звук дозволено", taps: "Дотики LCD", reactions: "Виконані реакції LCD", heap: "Вільна heap", psram: "Вільна PSRAM",
    ack: "Останнє ACK дисплея в цій сесії", none: "—", arm: "Активувати дисплей", greet: "Привітатися", stop: "Зупинити реакції робота",
    accepted: "Запит прийнято; перевірте стан і ACK дисплея.", refused: "Запит відхилено. Перевірте з’єднання та стан керування.",
    unknown: "Запит не підтверджено. Перевірте стан перед повтором; за потреби зупиніть робота довгим фізичним дотиком.",
    pending: "Надсилання запиту…", help: "Запустіть Studio через Start-KoKoStudio.ps1 і підключіть KoKo через USB. Пароль Wi-Fi не потрібен.",
    safety: "Лише дисплей. Короткий дотик в активному режимі може викликати рум’янець. Швидкі дотики або дотики в неактивному режимі рахуються без додаткових реакцій. Утримуйте фізичний LCD дві секунди, щоб зупинити мережу. Зміна вкладки не зупиняє робота.",
    applied: "Застосовано", rejected: "Відхилено", expired: "Протерміновано", duplicate: "Дублікат",
};
export const physicalMessages: Record<Locale, typeof en> = { "en-US": en, "pl-PL": pl, "uk-UA": uk };
