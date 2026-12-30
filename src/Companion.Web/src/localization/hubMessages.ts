import type { Page } from "../features/hub/pages.ts";
import type { Emotion } from "../features/face/emotionCatalog.ts";
import type { RobotReport } from "../contracts/physicalDevice.ts";
import type { OwnTexts } from "../features/tests/ownChecks.ts";
import type { Advice, LineId, LineState } from "../features/hub/readiness.ts";
import type { Locale } from "./messages.ts";
import type { Theme } from "../features/hub/theme.ts";

export type HubMessages = {
    nav: string; pages: Record<Page, string>; pc: string; resume: string; resumeHint: string;
    now: string; faceTitle: string; faceNote: string; needsBuild: string; robotFace: string; robotNote: string;
    sources: Record<RobotReport["source"], string>; moves: Record<RobotReport["move"], string>; speaking: string; recent: string;
    sleepTitle: string; awake: string; awakeHint: string; drowsy: string; drowsyHint: string; asleep: string; asleepHint: string; sleepNote: string;
    actions: string; talk: string; talkFaces: string; mood: string;
    allowed: string; on: string; off: string; unsupported: string; unknown: string; idleMotion: string; headTouch: string; camera: string;
    target: string; onPc: string; onRobot: string; robotNotReady: string; ownOnly: string; lookLink: string;
    self: string; button: string; marks: Record<"self" | "button", string>; plannedTitle: string; when: Partial<Record<Emotion, string>>; feelings: Record<RobotReport["feeling"], string>;
    remarksTitle: string; remarksOn: string; remarksHint: string;
    stickTitle: string; stickHint: string; stickFacing: string; stickView: string; stickViewHint: string; stickLive: string; stickLiveAlt: string; stickLiveOn: string; stickLiveWait: string; stickLiveFailed: string; stickOffline: string; stickOld: string; stickOff: string;
    movesHint: string; laterTitle: string; later: string[];
    daily: string; dailyHint: string; fresh: string; freshHint: string; rare: string; rareHint: string;
    seen: string; notSeen: string; own: OwnTexts;
    themeTitle: string; themeNote: string; themes: Record<Theme, string>;
    lookTitle: string; lookNote: string; lightTitle: string; lightNote: string; resetLook: string;
    facesTitle: string; facesHint: string; facesOn: string; facesStarting: string; facesFailed: string; facesGone: string; facesOld: string; facesHeld: string;
    ready: { title: string; start: string; startHint: string; started: string; notYet: string; lines: Record<LineId, string>; states: Record<LineState, string>; advice: Record<Advice, string> };
    simulation: string; simulationHint: string; technical: string; technicalHint: string;
};

const en: HubMessages = {
    nav: "Pages", pages: { home: "Companion", chat: "Conversation", emotions: "Emotions", moves: "Moves and camera", checks: "Checks", character: "Character and look", settings: "Settings" },
    pc: "PC", resume: "Resume output", resumeHint: "Everything is stopped. Press “Resume output” before you start again.",
    now: "What Companion is doing", faceTitle: "Face from the PC", needsBuild: "needs a new robot build",
    faceNote: "This is what the PC shows. This robot does not report its own face.",
    robotFace: "Face on the robot", robotNote: "The robot reports it itself, about once a second.", speaking: "speaks", recent: "Just now",
    sources: { own: "chosen by itself", touch: "because of a touch", hub: "from the PC" },
    moves: { none: "head at rest", look: "looks around", pet: "leans into the hand", drowsy: "nods off", nod: "nods yes", shake: "shakes no", turn: "turns the head", center: "head to the front", steer: "follows the joystick" },
    sleepTitle: "Sleep", awake: "Awake", awakeHint: "looks around", drowsy: "Fighting sleep", drowsyHint: "after 15 minutes alone", asleep: "Asleep", asleepHint: "after 30 minutes, a stroke wakes it",
    sleepNote: "This robot does not tell the PC whether it sleeps.",
    actions: "Quick actions", talk: "Talk", talkFaces: "Emotions while talking", mood: "Mood",
    allowed: "What is allowed now", on: "on", off: "off", unsupported: "not in this robot", unknown: "unknown", idleMotion: "Moves by itself", headTouch: "Head sensor", camera: "Camera",
    target: "Where to show", onPc: "Only on the PC", onRobot: "Also on the robot", robotNotReady: "Activate the robot on the Companion page first.", ownOnly: "the robot shows it only by itself", lookLink: "Face color and style",
    self: "Companion uses it by itself", button: "Only by a button", marks: { self: "automatic", button: "button only" }, plannedTitle: "Planned",
    when: { neutral: "at rest", happy: "touch, greeting, conversation", affection: "when stroked", curious: "when looking around", shy: "when petted", wink: "when petted, rarely", skeptical: "enough petting, or a no", angry: "far too much petting, or hurtful words", sad: "the head goes down, no tear", offended: "after the anger, or hurtful words", crying: "only hurtful words, more often in a bad mood: a tear, the head turns away", drowsy: "after 15 minutes alone", peek: "while fighting sleep", sleepy: "after 30 minutes" },
    feelings: { pleased: "likes petting", enough: "enough petting for now", annoyed: "annoyed by petting", offended: "offended, forgives in a minute or two" },
    remarksTitle: "Grumbling", remarksOn: "Say something sarcastic after too much petting", remarksHint: "Only while the conversation faces are on and there is no silence.",
    stickTitle: "Joystick", stickHint: "Hold and pull, or use the arrow keys. Let go and the head stops.", stickFacing: "I am facing Companion", stickLive: "Live camera picture", stickLiveAlt: "What Companion sees now", stickLiveOn: "Live. The camera is on while you look.", stickLiveWait: "The camera is starting…", stickLiveFailed: "The camera view ended. Switch it off and on again.", stickView: "A new photo after each stop", stickViewHint: "The camera turns on for each photo, about 4 seconds, and the stick waits. The photo is on the card beside.", stickOffline: "Companion is not connected.", stickOld: "This robot does not know the joystick yet. It needs the next robot build.", stickOff: "First press Start, and turn the silence off.",
    movesHint: "Every switch here acts on the robot or simulator shown above.", laterTitle: "Later", later: ["Look left, right, up and down"],
    daily: "Every day", dailyHint: "Enough to know that Companion is fine.", fresh: "New, look yourself", freshHint: "Only you can see these. Nothing is sent to the robot.",
    rare: "Only when needed", rareHint: "Older checks: the photo and the head moves by command.",
    seen: "Works", notSeen: "Does not work",
    own: {
        looks: { title: "Looks around", about: "An active Companion turns the head by itself every 6 to 20 seconds." },
        lift: { title: "Leans into the hand", about: "Stroke the head for about 4 seconds: hearts, and the head lifts." },
        drowsy: { title: "Fights sleep", about: "Leave Companion alone for 15 minutes: the eyes close and open, the head nods." },
        sleep: { title: "Sleeps and wakes up", about: "After 30 minutes it sleeps. A stroke wakes it." },
    },
    themeTitle: "Look of Studio", themeNote: "Only this browser. The robot does not change.", themes: { night: "Night", workshop: "Workshop", forest: "Forest", evening: "Evening" },
    lookTitle: "Look", lookNote: "Changes the face on every page of Studio. A robot with the new build wears it at once.",
    lightTitle: "Light", lightNote: "The colored light of the robot will be set here later, also by mood.", resetLook: "Reset look",
    facesTitle: "Show conversation emotions on the robot", facesHint: "Also activates the robot: it will look around by itself.", facesOn: "On until Stop or until the connection ends.",
    facesStarting: "Turning on…", facesFailed: "That did not work. Check the bar at the top and try again.", facesGone: "The robot is not connected.",
    facesOld: "This robot build cannot do it.", facesHeld: "Press “Resume output” at the top first.",
    ready: {
        title: "Ready to start?", start: "Start", startHint: "Activates the robot and shows the conversation faces on it. It will look around by itself.",
        started: "Started. STOP at the top ends it.", notYet: "Start works when nothing is red or waiting.",
        lines: { pc: "Program on the PC", held: "Reactions", model: "AI model", voices: "Voices", robot: "Robot", build: "Robot build", pairing: "Pairing with the robot" },
        states: { ok: "fine", wait: "checking…", warn: "works, but look", bad: "needs you" },
        advice: {
            pcOffline: "Run Start-CompanionAll.ps1 in PowerShell as administrator.",
            held: "Everything is stopped. Press “Resume output” at the top.",
            modelNotLoaded: "Still loading, or unloaded after a break. The first reply may fail; then send it again.",
            modelMissing: "The model is not on this PC. Tell Claude.",
            modelOffline: "Ollama does not answer. Restart Start-CompanionAll.ps1.",
            voicesMissing: "Not every language has a voice. Replies can still be read.",
            robotOff: "Turn the robot on and wait a minute. After it was fully off, connect it by USB and run connect-companion.py.",
            robotDisabled: "Studio was started without the robot. Run Start-CompanionAll.ps1.",
            buildOld: "This robot build does not know everything Studio can do.",
            pairingSoon: "Full days left: {days}. Restart Companion, it renews the pairing by itself.",
            pairingOver: "Less than a day left. Restart Companion now, it renews the pairing by itself.",
        },
    },
    simulation: "Practice without the robot", simulationHint: "Simulated events for the pet state on the PC.", technical: "Technical data", technicalHint: "For finding faults.",
};
const pl: HubMessages = {
    nav: "Strony", pages: { home: "Companion", chat: "Rozmowa", emotions: "Emocje", moves: "Ruchy i kamera", checks: "Testy", character: "Charakter i wygląd", settings: "Ustawienia" },
    pc: "PC", resume: "Wznów reakcje", resumeHint: "Wszystko jest zatrzymane. Naciśnij „Wznów reakcje”, zanim zaczniesz ponownie.",
    now: "Co robi Companion", faceTitle: "Twarz z komputera", needsBuild: "wymaga nowej wersji robota",
    faceNote: "Tak pokazuje to komputer. Ten robot nie zgłasza swojej miny.",
    robotFace: "Twarz na robocie", robotNote: "Robot sam ją zgłasza, mniej więcej co sekundę.", speaking: "mówi", recent: "Przed chwilą",
    sources: { own: "wybrał sam", touch: "z powodu dotyku", hub: "z komputera" },
    moves: { none: "głowa nieruchoma", look: "rozgląda się", pet: "wtula się w dłoń", drowsy: "głowa opada ze snu", nod: "kiwa „tak”", shake: "kręci „nie”", turn: "obraca głowę", center: "głowa prosto", steer: "słucha joysticka" },
    sleepTitle: "Sen", awake: "Nie śpi", awakeHint: "rozgląda się", drowsy: "Walczy ze snem", drowsyHint: "po 15 minutach samotności", asleep: "Śpi", asleepHint: "po 30 minutach, budzi go głaskanie",
    sleepNote: "Ten robot nie mówi komputerowi, czy śpi.",
    actions: "Szybkie działania", talk: "Porozmawiaj", talkFaces: "Emocje podczas rozmowy", mood: "Nastrój",
    allowed: "Co jest teraz dozwolone", on: "włączone", off: "wyłączone", unsupported: "tego robot nie ma", unknown: "nie wiadomo", idleMotion: "Rusza się sam", headTouch: "Czujnik głowy", camera: "Kamera",
    target: "Gdzie pokazać", onPc: "Tylko na komputerze", onRobot: "Także na robocie", robotNotReady: "Najpierw aktywuj robota na stronie Companion.", ownOnly: "robot pokazuje to tylko sam", lookLink: "Kolor i styl twarzy",
    self: "Companion używa sam", button: "Tylko przyciskiem", marks: { self: "automatycznie", button: "tylko przycisk" }, plannedTitle: "Planowane",
    when: { neutral: "w spoczynku", happy: "dotyk, powitanie, rozmowa", affection: "podczas głaskania", curious: "gdy się rozgląda", shy: "podczas głaskania", wink: "podczas głaskania, rzadko", skeptical: "dość głaskania albo „nie”", angry: "o wiele za dużo głaskania albo przykre słowa", sad: "głowa się opuszcza, bez łzy", offended: "gdy złość mija albo przykre słowa", crying: "tylko przykre słowa, częściej w złym nastroju: łza, głowa się odwraca", drowsy: "po 15 minutach samotności", peek: "gdy walczy ze snem", sleepy: "po 30 minutach" },
    feelings: { pleased: "lubi głaskanie", enough: "na razie dość głaskania", annoyed: "głaskanie drażni", offended: "obraza, przejdzie za minutę lub dwie" },
    remarksTitle: "Marudzenie", remarksOn: "Powiedz coś sarkastycznego po zbyt długim głaskaniu", remarksHint: "Tylko gdy miny rozmowy są włączone i nie ma ciszy.",
    stickTitle: "Joystick", stickHint: "Przytrzymaj i ciągnij albo użyj strzałek. Puść, a głowa się zatrzyma.", stickFacing: "Siedzę naprzeciwko Companion", stickLive: "Obraz z kamery na żywo", stickLiveAlt: "To widzi teraz Companion", stickLiveOn: "Na żywo. Kamera działa, dopóki patrzysz.", stickLiveWait: "Kamera się włącza…", stickLiveFailed: "Obraz z kamery się zakończył. Wyłącz go i włącz ponownie.", stickView: "Nowe zdjęcie po każdym zatrzymaniu", stickViewHint: "Kamera włącza się na każde zdjęcie, około 4 sekund, a joystick czeka. Zdjęcie jest na karcie obok.", stickOffline: "Companion nie jest połączony.", stickOld: "Ten robot nie zna jeszcze joysticka. Potrzebna jest następna wersja robota.", stickOff: "Najpierw naciśnij Start i wyłącz ciszę.",
    movesHint: "Każdy przełącznik działa na robota lub symulator pokazany u góry.", laterTitle: "Później", later: ["Spójrz w lewo, w prawo, w górę i w dół"],
    daily: "Codzienne", dailyHint: "Wystarczą, aby wiedzieć, że z Companion wszystko dobrze.", fresh: "Nowe, sprawdź sam", freshHint: "To widzisz tylko ty. Nic nie jest wysyłane do robota.",
    rare: "Tylko w razie potrzeby", rareHint: "Starsze testy: zdjęcie i ruchy głowy na polecenie.",
    seen: "Działa", notSeen: "Nie działa",
    own: {
        looks: { title: "Rozgląda się", about: "Aktywny Companion sam obraca głowę co 6–20 sekund." },
        lift: { title: "Wtula się w dłoń", about: "Głaszcz głowę około 4 sekund: serduszka, a głowa się unosi." },
        drowsy: { title: "Walczy ze snem", about: "Zostaw Companion na 15 minut: oczy zamykają się i otwierają, głowa opada." },
        sleep: { title: "Zasypia i budzi się", about: "Po 30 minutach śpi. Głaskanie go budzi." },
    },
    themeTitle: "Wygląd Studio", themeNote: "Tylko w tej przeglądarce. Robot się nie zmienia.", themes: { night: "Noc", workshop: "Warsztat", forest: "Las", evening: "Wieczór" },
    lookTitle: "Wygląd", lookNote: "Zmienia twarz na wszystkich stronach Studio. Robot z nową wersją przyjmuje go od razu.",
    lightTitle: "Podświetlenie", lightNote: "Tu później ustawisz kolorowe światło robota, także według nastroju.", resetLook: "Przywróć wygląd",
    facesTitle: "Pokazuj emocje z rozmowy na robocie", facesHint: "Aktywuje też robota: będzie sam się rozglądał.", facesOn: "Włączone do Stop albo do utraty połączenia.",
    facesStarting: "Włączam…", facesFailed: "Nie udało się. Sprawdź pasek u góry i spróbuj ponownie.", facesGone: "Robot nie jest połączony.",
    facesOld: "Ta wersja robota tego nie potrafi.", facesHeld: "Najpierw naciśnij „Wznów reakcje” u góry.",
    ready: {
        title: "Gotowe do startu?", start: "Start", startHint: "Aktywuje robota i pokazuje na nim miny z rozmowy. Będzie sam się rozglądał.",
        started: "Uruchomione. STOP u góry to kończy.", notYet: "Start działa, gdy nic nie jest czerwone ani sprawdzane.",
        lines: { pc: "Program na PC", held: "Reakcje", model: "Model AI", voices: "Głosy", robot: "Robot", build: "Wersja robota", pairing: "Parowanie z robotem" },
        states: { ok: "w porządku", wait: "sprawdzam…", warn: "działa, ale spójrz", bad: "wymaga Ciebie" },
        advice: {
            pcOffline: "Uruchom Start-CompanionAll.ps1 w PowerShell jako administrator.",
            held: "Wszystko jest zatrzymane. Naciśnij „Wznów reakcje” u góry.",
            modelNotLoaded: "Jeszcze się ładuje albo zwolnił się po przerwie. Pierwsza odpowiedź może się nie udać, wtedy wyślij ją ponownie.",
            modelMissing: "Nie ma tego modelu na PC. Napisz do Claude.",
            modelOffline: "Ollama nie odpowiada. Uruchom ponownie Start-CompanionAll.ps1.",
            voicesMissing: "Nie każdy język ma głos. Odpowiedzi nadal można czytać.",
            robotOff: "Włącz robota i poczekaj minutę. Po pełnym wyłączeniu podłącz go przez USB i uruchom connect-companion.py.",
            robotDisabled: "Studio działa bez robota. Uruchom Start-CompanionAll.ps1.",
            buildOld: "Ta wersja robota nie zna wszystkiego, co potrafi Studio.",
            pairingSoon: "Pełnych dni do końca: {days}. Uruchom Companion ponownie, sam odnowi parowanie.",
            pairingOver: "Został mniej niż dzień. Uruchom Companion ponownie teraz, sam odnowi parowanie.",
        },
    },
    simulation: "Ćwiczenia bez robota", simulationHint: "Symulowane zdarzenia dla stanu zwierzaka na komputerze.", technical: "Dane techniczne", technicalHint: "Do szukania usterek.",
};
const uk: HubMessages = {
    nav: "Сторінки", pages: { home: "Companion", chat: "Розмова", emotions: "Емоції", moves: "Рухи й камера", checks: "Перевірки", character: "Характер і вигляд", settings: "Налаштування" },
    pc: "ПК", resume: "Продовжити", resumeHint: "Усе зупинено. Натисни «Продовжити», перш ніж починати знову.",
    now: "Що робить Companion", faceTitle: "Обличчя з ПК", needsBuild: "потрібна нова збірка",
    faceNote: "Так його показує комп’ютер. Цей робот не повідомляє про своє обличчя.",
    robotFace: "Обличчя на роботі", robotNote: "Робот сам про нього повідомляє, приблизно раз на секунду.", speaking: "говорить", recent: "Щойно",
    sources: { own: "вибрав сам", touch: "через дотик", hub: "з ПК" },
    moves: { none: "голова нерухома", look: "роззирається", pet: "тягнеться до руки", drowsy: "клює носом", nod: "киває «так»", shake: "хитає «ні»", turn: "повертає голову", center: "голова прямо", steer: "слухається джойстика" },
    sleepTitle: "Сон", awake: "Не спить", awakeHint: "роззирається", drowsy: "Бореться зі сном", drowsyHint: "після 15 хвилин самоти", asleep: "Спить", asleepHint: "після 30 хвилин, погладжування будить",
    sleepNote: "Цей робот не каже комп’ютеру, чи він спить.",
    actions: "Швидкі дії", talk: "Поговорити", talkFaces: "Емоції під час розмови", mood: "Настрій",
    allowed: "Що зараз дозволено", on: "увімкнено", off: "вимкнено", unsupported: "цей робот не вміє", unknown: "невідомо", idleMotion: "Рухається сам", headTouch: "Датчик голови", camera: "Камера",
    target: "Де показати", onPc: "Лише на ПК", onRobot: "Також на роботі", robotNotReady: "Спершу активуй робота на сторінці Companion.", ownOnly: "робот показує лише сам", lookLink: "Колір і стиль обличчя",
    self: "Companion використовує сам", button: "Лише кнопкою", marks: { self: "автоматично", button: "лише кнопкою" }, plannedTitle: "Заплановано",
    when: { neutral: "коли нічого не відбувається", happy: "дотик, вітання, розмова", affection: "коли гладять", curious: "коли роззирається", shy: "коли гладять", wink: "коли гладять, зрідка", skeptical: "досить гладити або «ні»", angry: "коли загладили зовсім або образили словами", sad: "голова опускається, без сльози", offended: "коли злість минає або образили словами", crying: "лише від образливих слів, частіше в поганому настрої: сльоза, голова відвертається", drowsy: "після 15 хвилин самоти", peek: "поки бореться зі сном", sleepy: "після 30 хвилин" },
    feelings: { pleased: "погладжування приємне", enough: "поки досить гладити", annoyed: "погладжування дратує", offended: "образа, мине за хвилину-дві" },
    remarksTitle: "Бурчання", remarksOn: "Казати щось саркастичне, коли загладили", remarksHint: "Лише коли обличчя розмови ввімкнені й немає тиші.",
    stickTitle: "Джойстик", stickHint: "Тримай і тягни, або користуйся стрілками. Відпусти, і голова зупиниться.", stickFacing: "Я сиджу навпроти Companion", stickLive: "Жива картинка з камери", stickLiveAlt: "Це зараз бачить Companion", stickLiveOn: "Наживо. Камера працює, поки ти дивишся.", stickLiveWait: "Камера вмикається…", stickLiveFailed: "Картинка з камери закінчилась. Вимкни її та увімкни знову.", stickView: "Нове фото після кожної зупинки", stickViewHint: "Камера вмикається на кожне фото, приблизно на 4 секунди, а джойстик чекає. Фото на картці поруч.", stickOffline: "Companion не з'єднаний.", stickOld: "Цей робот ще не знає джойстика. Потрібна наступна збірка робота.", stickOff: "Спершу натисни «Старт» і вимкни тишу.",
    movesHint: "Кожна кнопка тут діє на робота або симулятор, який показано зверху.", laterTitle: "Пізніше", later: ["Подивись вліво, вправо, вгору, вниз"],
    daily: "Щоденні", dailyHint: "Їх досить, щоб знати, що з Companion все гаразд.", fresh: "Нове, глянь сам", freshHint: "Це бачиш лише ти. Роботу нічого не надсилається.",
    rare: "Лише за потреби", rareHint: "Старіші перевірки: фото й рухи голови за командою.",
    seen: "Працює", notSeen: "Не працює",
    own: {
        looks: { title: "Роззирається", about: "Активний Companion сам повертає голову кожні 6–20 секунд." },
        lift: { title: "Тягнеться до руки", about: "Гладь голову близько 4 секунд: сердечка, і голова підіймається." },
        drowsy: { title: "Бореться зі сном", about: "Не чіпай Companion 15 хвилин: очі заплющуються й розплющуються, голова клює." },
        sleep: { title: "Засинає і прокидається", about: "Після 30 хвилин спить. Погладжування будить." },
    },
    themeTitle: "Вигляд Studio", themeNote: "Лише в цьому браузері. Робот не змінюється.", themes: { night: "Ніч", workshop: "Майстерня", forest: "Ліс", evening: "Вечір" },
    lookTitle: "Вигляд", lookNote: "Змінює обличчя на всіх сторінках Studio. Робот із новою збіркою одразу його одягає.",
    lightTitle: "Підсвітка", lightNote: "Тут пізніше буде кольорове світло робота, також під настрій.", resetLook: "Скинути вигляд",
    facesTitle: "Показувати емоції розмови на роботі", facesHint: "Також активує робота: він сам озиратиметься.", facesOn: "Увімкнено до СТОП або до втрати зв’язку.",
    facesStarting: "Вмикаю…", facesFailed: "Не вийшло. Подивися на рядок угорі й спробуй ще раз.", facesGone: "Робот не на зв’язку.",
    facesOld: "Ця збірка робота так не вміє.", facesHeld: "Спершу натисни «Продовжити» вгорі.",
    ready: {
        title: "Чи все готово?", start: "Почати", startHint: "Активує робота й показує на ньому емоції розмови. Він сам озиратиметься.",
        started: "Запущено. СТОП угорі все завершить.", notYet: "Кнопка запрацює, коли не буде червоних рядків і перевірка закінчиться.",
        lines: { pc: "Програма на ПК", held: "Реакції", model: "Модель ШІ", voices: "Голоси", robot: "Робот", build: "Збірка робота", pairing: "Пара з роботом" },
        states: { ok: "гаразд", wait: "перевіряю…", warn: "працює, але глянь", bad: "потрібен ти" },
        advice: {
            pcOffline: "Запусти Start-CompanionAll.ps1 у PowerShell від імені адміністратора.",
            held: "Усе зупинено. Натисни «Продовжити» вгорі.",
            modelNotLoaded: "Ще завантажується або вивантажилась після перерви. Перша відповідь може не вийти, тоді надішли ще раз.",
            modelMissing: "Цієї моделі немає на ПК. Напиши Claude.",
            modelOffline: "Ollama не відповідає. Перезапусти Start-CompanionAll.ps1.",
            voicesMissing: "Не кожна мова має голос. Відповіді можна читати.",
            robotOff: "Увімкни робота й зачекай хвилину. Якщо він був повністю вимкнений, під’єднай USB і запусти connect-companion.py.",
            robotDisabled: "Studio запущено без робота. Запусти Start-CompanionAll.ps1.",
            buildOld: "Ця збірка робота знає не все, що вміє Studio.",
            pairingSoon: "Повних днів залишилося: {days}. Перезапусти Companion, він сам оновить пару.",
            pairingOver: "Залишилося менше доби. Перезапусти Companion зараз, він сам оновить пару.",
        },
    },
    simulation: "Тренування без робота", simulationHint: "Вигадані події для стану Companion на комп’ютері.", technical: "Технічні дані", technicalHint: "Щоб шукати несправності.",
};
export const hubMessages: Record<Locale, HubMessages> = { "en-US": en, "pl-PL": pl, "uk-UA": uk };
