using System.Text.RegularExpressions;
using Companion.Application.Dialog;

namespace Companion.Host.Providers;

// A small local model retells a joke well and invents one badly. Short folk jokes, retold for this project.
internal static class LocalJokes
{
    private sealed record Joke(string Topic, string Text);

    private const string Doctor = @"лікар\w*|doktor\w*|lekarz\w*|doctors?", Code = @"програміст\w*|програмуван\w*|код\w*|programi\w*|programmers?|cod(?:e|ing)",
        Cat = @"кіт|кот\w*|кішк\w*|kot\w*|koci\w*|cats?", Dog = @"собак\w*|пес|пс[аиі]\w*|pies|ps[ay]\w*|dogs?", Weather = @"погод\w*|синоптик\w*",
        Family = @"тещ\w*", School = @"школ\w*|вчител\w*|учн\w*|szko\w*|nauczyciel\w*|school|teachers?", Work = @"робот[аиіу]|начальник\w*|офіс\w*",
        Food = @"їж\w*|дієт\w*|ресторан\w*|офіціант\w*|jedzeni\w*|die[ct]\w*|restaurac\w*|food|restaurants?|waiters?", Fishing = @"риб\w*", Robot = @"робот(?:а|ів|ом|и)?|robot\w*";

    private static readonly Dictionary<string, Joke[]> Jokes = new(StringComparer.Ordinal)
    {
        ["uk-UA"] =
        [
            new(Doctor, "Пацієнт каже: «Лікарю, мене всі ігнорують». Лікар: «Наступний!»"),
            new(Doctor, "«Лікарю, у мене все болить: торкнуся коліна — болить, торкнуся чола — болить, торкнуся живота — болить». «Друже, у вас палець зламаний»."),
            new(Code, "Дружина каже програмістові: «Купи батон, а якщо будуть яйця, візьми десяток». Він приніс десять батонів. «Навіщо стільки?» — «Так яйця ж були»."),
            new(Code, "Скільки програмістів треба, щоб замінити лампочку? Жодного: це проблема заліза."),
            new(Cat, "Мій кіт учора впіймав мишу. Довелося купити нову, бездротову."),
            new(Cat, "Кіт розбудив мене о п'ятій ранку. Я встав, нагодував його, і він із чистою совістю ліг спати на моє місце."),
            new(Weather, "Синоптики ніколи не помиляються. Вони лише трохи плутають дату."),
            new(Family, "«Теща до вас надовго?» — «Доки не набридне». — «То вона навіть чаю не поп'є?»"),
            new(School, "Учителька: «Назви два займенники». Учень: «Хто, я?» — «Правильно, сідай»."),
            new(School, "«Тату, ти вмієш підписуватися із заплющеними очима?» — «Умію». — «Тоді підпиши мені щоденник»."),
            new(Work, "Начальник: «Чому ви спите на роботі?» — «Дитина вночі не дає спати». — «То беріть її з собою на роботу»."),
            new(Work, "«Чому ти запізнився?» — «Пізно вийшов з дому». — «А чому не вийшов раніше?» — «Бо виходити раніше було вже запізно»."),
            new(Food, "Я сів одразу на дві дієти, бо однією не наїдався."),
            new(Food, "«Офіціанте, у моєму супі муха!» — «Тихіше, бо зараз усі захочуть»."),
            new(Fishing, "«Як риболовля?» — «Чудово, за весь день жодного дзвінка від начальника». — «А риба?» — «Риба теж не дзвонила»."),
            new(Dog, "«Ваш собака вчора гнався за людиною на велосипеді!» — «Не може бути, мій собака не вміє їздити на велосипеді»."),
            new(Robot, "Робот заходить у бар. Бармен: «Роботів не обслуговуємо». Робот: «Нічого, скоро будете»."),
        ],
        ["pl-PL"] =
        [
            new(Doctor, "„Panie doktorze, wszyscy mnie ignorują”. „Następny, proszę!”"),
            new(Dog, "„Pański pies gonił wczoraj człowieka na rowerze!” „Niemożliwe, mój pies nie umie jeździć na rowerze”."),
            new(Food, "Jestem na dwóch dietach naraz, bo jedną się nie najadałem."),
            new(School, "Nauczycielka: „Wymień dwa zaimki”. Uczeń: „Kto, ja?” „Bardzo dobrze, siadaj”."),
            new(Cat, "Mój kot złapał wczoraj mysz. Musiałem kupić nową, bezprzewodową."),
            new(Code, "Ilu programistów trzeba, żeby wymienić żarówkę? Żadnego, to problem sprzętowy."),
        ],
        ["en-US"] =
        [
            new(Doctor, "\"Doctor, everybody ignores me.\" \"Next, please!\""),
            new(Dog, "\"Your dog chased a man on a bicycle yesterday!\" \"Impossible, my dog can't ride a bicycle.\""),
            new(Food, "I'm on two diets at once, because one didn't fill me up."),
            new(Cat, "My cat caught a mouse yesterday. I had to buy a new one, wireless this time."),
            new(Code, "His wife told a programmer: \"Buy a loaf of bread, and if they have eggs, get a dozen.\" He came home with twelve loaves. \"They had eggs.\""),
            new(School, "Teacher: \"Name two pronouns.\" Pupil: \"Who, me?\" \"Correct, sit down.\""),
        ],
    };

    private static bool Has(string text, string pattern) => Regex.IsMatch(text, @"\b(?:" + pattern + @")\b",
        RegexOptions.IgnoreCase | RegexOptions.CultureInvariant, TimeSpan.FromMilliseconds(100));

    private static bool IsRequest(string text) => text.Length <= 80
        && Has(text, @"анекдот\w*|розсміши|насміши|пожартуй|жарт\w*|dowcip\w*|kawał\w*|żart\w*|rozśmiesz|jokes?|make me laugh")
        && !Has(text, @"не|поясни\w*|зрозумі\w*|чому|чим|що|себе|nie|wyjaśnij|dlaczego|siebie|explain|don.t|why|not|what|yourself");

    private static bool AsksForMore(string text) => text.Length <= 60
        && Has(text, @"ще|інш\w*|наступн\w*|jeszcze|inn[yea]\w*|następny|another|more|next")
        && !Has(text, @"поясни\w*|чому|wyjaśnij|dlaczego|explain|why");

    public static string? Select(AiDialogRequest request, int sample)
    {
        if (!request.AllowHumor || !Jokes.TryGetValue(request.Locale, out var all)) return null;
        var history = request.History ?? [];
        if (!IsRequest(request.Text)
            && !(AsksForMore(request.Text) && history.Count > 0 && (IsRequest(history[^1].User) || AsksForMore(history[^1].User)))) return null;
        var topic = Regex.Match(request.Text, @"\b(?:про|о|about)\s+(.+)$",
            RegexOptions.IgnoreCase | RegexOptions.CultureInvariant, TimeSpan.FromMilliseconds(100));
        var fitting = topic.Success ? all.Where(joke => Has(topic.Groups[1].Value, joke.Topic)).ToArray() : all;
        // The model may change the quotes, so compare the letters only.
        var told = Letters(string.Concat(history.Select(turn => turn.Assistant)));
        var fresh = fitting.Where(joke => !told.Contains(Letters(joke.Text)[..20], StringComparison.Ordinal)).ToArray();
        return fresh.Length == 0 ? null : fresh[(int)((uint)sample % (uint)fresh.Length)].Text;
    }

    private static string Letters(string text) => string.Concat(text.Where(char.IsLetter)).ToLowerInvariant();
}
