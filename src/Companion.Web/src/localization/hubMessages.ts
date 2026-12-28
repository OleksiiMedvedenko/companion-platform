import type { Page } from "../features/hub/pages.ts";
import type { Emotion, planned } from "../features/face/emotionCatalog.ts";
import type { OwnTexts } from "../features/tests/ownChecks.ts";
import type { Locale } from "./messages.ts";

type Planned = (typeof planned)[number];
export type HubMessages = {
    nav: string; pages: Record<Page, string>; pc: string; resume: string; resumeHint: string;
    now: string; faceTitle: string; faceNote: string; needsBuild: string;
    sleepTitle: string; awake: string; awakeHint: string; drowsy: string; drowsyHint: string; asleep: string; asleepHint: string; sleepNote: string;
    actions: string; talk: string; talkFaces: string; mood: string;
    allowed: string; on: string; off: string; unsupported: string; unknown: string; idleMotion: string; headTouch: string; camera: string;
    target: string; onPc: string; onRobot: string; robotNotReady: string; ownOnly: string; lookLink: string;
    self: string; button: string; plannedTitle: string; when: Partial<Record<Emotion, string>>; planned: Record<Planned, { title: string; about: string }>;
    movesHint: string; laterTitle: string; later: string[];
    daily: string; dailyHint: string; fresh: string; freshHint: string; rare: string; rareHint: string;
    seen: string; notSeen: string; own: OwnTexts;
    lookTitle: string; lookNote: string; lightTitle: string; lightNote: string; resetLook: string;
    facesTitle: string; facesHint: string; facesOn: string; facesStarting: string; facesFailed: string; facesGone: string; facesOld: string; facesHeld: string;
    simulation: string; simulationHint: string; technical: string; technicalHint: string;
};

const en: HubMessages = {
    nav: "Pages", pages: { home: "Companion", chat: "Conversation", emotions: "Emotions", moves: "Moves and camera", checks: "Checks", character: "Character and look", settings: "Settings" },
    pc: "PC", resume: "Resume output", resumeHint: "Everything is stopped. Press “Resume output” before you start again.",
    now: "What Companion is doing", faceTitle: "Face from the PC", needsBuild: "needs a new robot build",
    faceNote: "This is what the PC shows. The robot does not report the faces it chooses by itself yet.",
    sleepTitle: "Sleep", awake: "Awake", awakeHint: "looks around", drowsy: "Fighting sleep", drowsyHint: "after 15 minutes alone", asleep: "Asleep", asleepHint: "after 30 minutes, a stroke wakes it",
    sleepNote: "The robot does not tell the PC yet whether it sleeps.",
    actions: "Quick actions", talk: "Talk", talkFaces: "Emotions while talking", mood: "Mood",
    allowed: "What is allowed now", on: "on", off: "off", unsupported: "not in this robot", unknown: "unknown", idleMotion: "Moves by itself", headTouch: "Head sensor", camera: "Camera",
    target: "Where to show", onPc: "Only on the PC", onRobot: "Also on the robot", robotNotReady: "Activate the robot on the Companion page first.", ownOnly: "the robot shows it only by itself", lookLink: "Face color and style",
    self: "Companion uses it by itself", button: "Only by a button", plannedTitle: "Planned",
    when: { neutral: "at rest", happy: "touch, greeting, conversation", affection: "when stroked", curious: "when looking around", drowsy: "after 15 minutes alone", peek: "while fighting sleep", sleepy: "after 30 minutes" },
    planned: { calmSad: { title: "Sad without a tear", about: "the head goes down" }, annoyed: { title: "Annoyed", about: "when petted too often" } },
    movesHint: "Every switch here acts on the robot or simulator shown above.", laterTitle: "Later", later: ["Look left, right, up and down", "Joystick with the camera picture"],
    daily: "Every day", dailyHint: "Enough to know that Companion is fine.", fresh: "New, look yourself", freshHint: "Only you can see these. Nothing is sent to the robot.",
    rare: "Only when needed", rareHint: "Older checks: the photo and the head moves by command.",
    seen: "Works", notSeen: "Does not work",
    own: {
        looks: { title: "Looks around", about: "An active Companion turns the head by itself every 6 to 20 seconds." },
        lift: { title: "Leans into the hand", about: "Stroke the head for about 4 seconds: hearts, and the head lifts." },
        drowsy: { title: "Fights sleep", about: "Leave Companion alone for 15 minutes: the eyes close and open, the head nods." },
        sleep: { title: "Sleeps and wakes up", about: "After 30 minutes it sleeps. A stroke wakes it." },
    },
    lookTitle: "Look", lookNote: "Changes the face on every page of Studio. The display of the robot keeps its own color until a new robot build.",
    lightTitle: "Light", lightNote: "The colored light of the robot will be set here later, also by mood.", resetLook: "Reset look",
    facesTitle: "Show these faces on the robot", facesHint: "Also activates the robot: it will look around by itself.", facesOn: "On until Stop or until the connection ends.",
    facesStarting: "Turning on…", facesFailed: "That did not work. Check the bar at the top and try again.", facesGone: "The robot is not connected.",
    facesOld: "This robot build cannot do it.", facesHeld: "Press “Resume output” at the top first.",
    simulation: "Practice without the robot", simulationHint: "Simulated events for the pet state on the PC.", technical: "Technical data", technicalHint: "For finding faults.",
};
const pl: HubMessages = {
    nav: "Strony", pages: { home: "Companion", chat: "Rozmowa", emotions: "Emocje", moves: "Ruchy i kamera", checks: "Testy", character: "Charakter i wygląd", settings: "Ustawienia" },
    pc: "PC", resume: "Wznów reakcje", resumeHint: "Wszystko jest zatrzymane. Naciśnij „Wznów reakcje”, zanim zaczniesz ponownie.",
    now: "Co robi Companion", faceTitle: "Twarz z komputera", needsBuild: "wymaga nowej wersji robota",
    faceNote: "Tak pokazuje to komputer. Robot nie zgłasza jeszcze min, które wybiera sam.",
    sleepTitle: "Sen", awake: "Nie śpi", awakeHint: "rozgląda się", drowsy: "Walczy ze snem", drowsyHint: "po 15 minutach samotności", asleep: "Śpi", asleepHint: "po 30 minutach, budzi go głaskanie",
    sleepNote: "Robot nie mówi jeszcze komputerowi, czy śpi.",
    actions: "Szybkie działania", talk: "Porozmawiaj", talkFaces: "Emocje podczas rozmowy", mood: "Nastrój",
    allowed: "Co jest teraz dozwolone", on: "włączone", off: "wyłączone", unsupported: "tego robot nie ma", unknown: "nie wiadomo", idleMotion: "Rusza się sam", headTouch: "Czujnik głowy", camera: "Kamera",
    target: "Gdzie pokazać", onPc: "Tylko na komputerze", onRobot: "Także na robocie", robotNotReady: "Najpierw aktywuj robota na stronie Companion.", ownOnly: "robot pokazuje to tylko sam", lookLink: "Kolor i styl twarzy",
    self: "Companion używa sam", button: "Tylko przyciskiem", plannedTitle: "Planowane",
    when: { neutral: "w spoczynku", happy: "dotyk, powitanie, rozmowa", affection: "podczas głaskania", curious: "gdy się rozgląda", drowsy: "po 15 minutach samotności", peek: "gdy walczy ze snem", sleepy: "po 30 minutach" },
    planned: { calmSad: { title: "Smutek bez łzy", about: "głowa się opuszcza" }, annoyed: { title: "Rozdrażnienie", about: "gdy głaszczesz za często" } },
    movesHint: "Każdy przełącznik działa na robota lub symulator pokazany u góry.", laterTitle: "Później", later: ["Spójrz w lewo, w prawo, w górę i w dół", "Joystick z obrazem kamery"],
    daily: "Codzienne", dailyHint: "Wystarczą, aby wiedzieć, że z Companion wszystko dobrze.", fresh: "Nowe, sprawdź sam", freshHint: "To widzisz tylko ty. Nic nie jest wysyłane do robota.",
    rare: "Tylko w razie potrzeby", rareHint: "Starsze testy: zdjęcie i ruchy głowy na polecenie.",
    seen: "Działa", notSeen: "Nie działa",
    own: {
        looks: { title: "Rozgląda się", about: "Aktywny Companion sam obraca głowę co 6–20 sekund." },
        lift: { title: "Wtula się w dłoń", about: "Głaszcz głowę około 4 sekund: serduszka, a głowa się unosi." },
        drowsy: { title: "Walczy ze snem", about: "Zostaw Companion na 15 minut: oczy zamykają się i otwierają, głowa opada." },
        sleep: { title: "Zasypia i budzi się", about: "Po 30 minutach śpi. Głaskanie go budzi." },
    },
    lookTitle: "Wygląd", lookNote: "Zmienia twarz na wszystkich stronach Studio. Ekran robota zachowuje swój kolor do nowej wersji robota.",
    lightTitle: "Podświetlenie", lightNote: "Tu później ustawisz kolorowe światło robota, także według nastroju.", resetLook: "Przywróć wygląd",
    facesTitle: "Pokazuj te miny na robocie", facesHint: "Aktywuje też robota: będzie sam się rozglądał.", facesOn: "Włączone do Stop albo do utraty połączenia.",
    facesStarting: "Włączam…", facesFailed: "Nie udało się. Sprawdź pasek u góry i spróbuj ponownie.", facesGone: "Robot nie jest połączony.",
    facesOld: "Ta wersja robota tego nie potrafi.", facesHeld: "Najpierw naciśnij „Wznów reakcje” u góry.",
    simulation: "Ćwiczenia bez robota", simulationHint: "Symulowane zdarzenia dla stanu zwierzaka na komputerze.", technical: "Dane techniczne", technicalHint: "Do szukania usterek.",
};
const uk: HubMessages = {
    nav: "Сторінки", pages: { home: "Companion", chat: "Розмова", emotions: "Емоції", moves: "Рухи й камера", checks: "Перевірки", character: "Характер і вигляд", settings: "Налаштування" },
    pc: "ПК", resume: "Продовжити", resumeHint: "Усе зупинено. Натисни «Продовжити», перш ніж починати знову.",
    now: "Що робить Companion", faceTitle: "Обличчя з ПК", needsBuild: "потрібна нова збірка",
    faceNote: "Так його показує комп’ютер. Робот ще не повідомляє, яке обличчя вибрав сам.",
    sleepTitle: "Сон", awake: "Не спить", awakeHint: "роззирається", drowsy: "Бореться зі сном", drowsyHint: "після 15 хвилин самоти", asleep: "Спить", asleepHint: "після 30 хвилин, погладжування будить",
    sleepNote: "Робот ще не каже комп’ютеру, чи він спить.",
    actions: "Швидкі дії", talk: "Поговорити", talkFaces: "Емоції під час розмови", mood: "Настрій",
    allowed: "Що зараз дозволено", on: "увімкнено", off: "вимкнено", unsupported: "цей робот не вміє", unknown: "невідомо", idleMotion: "Рухається сам", headTouch: "Датчик голови", camera: "Камера",
    target: "Де показати", onPc: "Лише на ПК", onRobot: "Також на роботі", robotNotReady: "Спершу активуй робота на сторінці Companion.", ownOnly: "робот показує лише сам", lookLink: "Колір і стиль обличчя",
    self: "Companion використовує сам", button: "Лише кнопкою", plannedTitle: "Заплановано",
    when: { neutral: "коли нічого не відбувається", happy: "дотик, вітання, розмова", affection: "коли гладять", curious: "коли роззирається", drowsy: "після 15 хвилин самоти", peek: "поки бореться зі сном", sleepy: "після 30 хвилин" },
    planned: { calmSad: { title: "Смуток без сльози", about: "голова опускається" }, annoyed: { title: "Роздратування", about: "коли гладять занадто часто" } },
    movesHint: "Кожна кнопка тут діє на робота або симулятор, який показано зверху.", laterTitle: "Пізніше", later: ["Подивись вліво, вправо, вгору, вниз", "Джойстик із картинкою камери"],
    daily: "Щоденні", dailyHint: "Їх досить, щоб знати, що з Companion все гаразд.", fresh: "Нове, глянь сам", freshHint: "Це бачиш лише ти. Роботу нічого не надсилається.",
    rare: "Лише за потреби", rareHint: "Старіші перевірки: фото й рухи голови за командою.",
    seen: "Працює", notSeen: "Не працює",
    own: {
        looks: { title: "Роззирається", about: "Активний Companion сам повертає голову кожні 6–20 секунд." },
        lift: { title: "Тягнеться до руки", about: "Гладь голову близько 4 секунд: сердечка, і голова підіймається." },
        drowsy: { title: "Бореться зі сном", about: "Не чіпай Companion 15 хвилин: очі заплющуються й розплющуються, голова клює." },
        sleep: { title: "Засинає і прокидається", about: "Після 30 хвилин спить. Погладжування будить." },
    },
    lookTitle: "Вигляд", lookNote: "Змінює обличчя на всіх сторінках Studio. Дисплей робота лишає свій колір до нової збірки.",
    lightTitle: "Підсвітка", lightNote: "Тут пізніше буде кольорове світло робота, також під настрій.", resetLook: "Скинути вигляд",
    facesTitle: "Показувати ці емоції на роботі", facesHint: "Також активує робота: він сам озиратиметься.", facesOn: "Увімкнено до СТОП або до втрати зв’язку.",
    facesStarting: "Вмикаю…", facesFailed: "Не вийшло. Подивися на рядок угорі й спробуй ще раз.", facesGone: "Робот не на зв’язку.",
    facesOld: "Ця збірка робота так не вміє.", facesHeld: "Спершу натисни «Продовжити» вгорі.",
    simulation: "Тренування без робота", simulationHint: "Вигадані події для стану Companion на комп’ютері.", technical: "Технічні дані", technicalHint: "Щоб шукати несправності.",
};
export const hubMessages: Record<Locale, HubMessages> = { "en-US": en, "pl-PL": pl, "uk-UA": uk };
