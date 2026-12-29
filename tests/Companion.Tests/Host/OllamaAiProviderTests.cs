using System.Net;
using System.Text;
using System.Text.Json;
using Companion.Application.Dialog;
using Companion.Domain.Behavior;
using Companion.Host.Providers;
using Companion.Host.Context;
using Xunit;
using Microsoft.Extensions.Configuration;

namespace Companion.Tests.Host;

public sealed class OllamaAiProviderTests
{
    private static AiDialogRequest Request(string locale = "en-US") =>
        new("Tell me about gravity.", locale, new(), false);

    private static string Envelope(string content) => JsonSerializer.Serialize(new
    {
        done = true,
        done_reason = "stop",
        message = new { role = "assistant", content }
    });

    private static HttpResponseMessage Response(string body, HttpStatusCode status = HttpStatusCode.OK) =>
        new(status) { Content = new StringContent(body, Encoding.UTF8, "application/json") };

    private sealed class StubNormalizer(ContextResolution result) : IInputNormalizer
    {
        public Task<ContextResolution> ResolveAsync(AiDialogRequest request, CancellationToken cancellationToken)
        {
            cancellationToken.ThrowIfCancellationRequested();
            return Task.FromResult(result);
        }
    }

    [Fact]
    public async Task SendsOriginalAndQualifiedSuggestionWithoutReplacingTheUserTurn()
    {
        const string original = "що цікавого муні розкажеш";
        const string suggestion = "що цікавого мені розкажеш";
        using var handler = new Handler(async (message, ct) =>
        {
            using var json = JsonDocument.Parse(await message.Content!.ReadAsStringAsync(ct));
            var messages = json.RootElement.GetProperty("messages");
            Assert.Contains("likely spelling repair", messages[0].GetProperty("content").GetString());
            using var user = JsonDocument.Parse(messages[messages.GetArrayLength() - 1].GetProperty("content").GetString()!);
            Assert.Equal(original, user.RootElement.GetProperty("originalUserText").GetString());
            Assert.Equal(suggestion, user.RootElement.GetProperty("correctedReading").GetString());
            Assert.Equal("uncalibrated_selected", user.RootElement.GetProperty("suggestionStatus").GetString());
            return Response(Envelope("""{"text":"Привіт.","locale":"uk-UA","emotion":"neutral"}"""));
        });
        var result = new ContextResolution(original, suggestion, Edits: [new("муні", "мені")]);
        await new OllamaAiProvider(new Factory(handler), new(), new StubNormalizer(result))
            .GenerateAsync(Request("uk-UA") with { Text = original }, TestContext.Current.CancellationToken);
    }

    [Fact]
    public async Task RejectsNormalizerSuggestionThatDoesNotMatchItsEdits()
    {
        const string original = "не вимикай Companion";
        using var handler = new Handler(async (message, ct) =>
        {
            using var json = JsonDocument.Parse(await message.Content!.ReadAsStringAsync(ct));
            Assert.Equal(original, json.RootElement.GetProperty("messages")[1].GetProperty("content").GetString());
            return Response(Envelope("""{"text":"Залишаю ввімкненим.","locale":"uk-UA","emotion":"neutral"}"""));
        });
        var invalid = new ContextResolution(original, "вимикай Companion", Edits: [new("не", "")]);
        await new OllamaAiProvider(new Factory(handler), new(), new StubNormalizer(invalid))
            .GenerateAsync(Request("uk-UA") with { Text = original }, TestContext.Current.CancellationToken);
    }

    [Fact]
    public async Task PrefersFullReadingOverPartialCorrection()
    {
        const string original = "розкаєени муні щось цікаве";
        using var handler = new Handler(async (message, ct) =>
        {
            using var json = JsonDocument.Parse(await message.Content!.ReadAsStringAsync(ct));
            using var user = JsonDocument.Parse(json.RootElement.GetProperty("messages")[1].GetProperty("content").GetString()!);
            var readings = user.RootElement.GetProperty("possibleReadings");
            Assert.Equal(1, readings.GetArrayLength());
            Assert.Equal("розкажи мені щось цікаве", readings[0].GetString());
            return Response(Envelope("""{"text":"Цікавинка: у восьминога три серця.","locale":"uk-UA","emotion":"neutral"}"""));
        });
        var accepted = new ContextEdit("муні", "мені");
        var tentative = new ContextEdit("розкаєени", "розкажи");
        var resolution = new ContextResolution(original, "розкаєени мені щось цікаве",
            Edits: [accepted], Alternatives: [new("розкажи мені щось цікаве", [accepted, tentative])]);
        await new OllamaAiProvider(new Factory(handler), new(), new StubNormalizer(resolution), allowAmbiguous: true)
            .GenerateAsync(Request("uk-UA") with { Text = original }, TestContext.Current.CancellationToken);
    }

    [Fact]
    public async Task WithholdsAmbiguousReadingsWhenExperimentalGateIsOff()
    {
        const string original = "де дивитися помлку в збірці?";
        using var handler = new Handler(async (message, ct) =>
        {
            using var json = JsonDocument.Parse(await message.Content!.ReadAsStringAsync(ct));
            Assert.Equal(original, json.RootElement.GetProperty("messages")[1].GetProperty("content").GetString());
            return Response(Envelope("""{"text":"Покажи першу помилку збірки.","locale":"uk-UA","emotion":"neutral"}"""));
        });
        var option = new ContextEdit("помлку", "помилку");
        var resolution = new ContextResolution(original,
            Alternatives: [new("де дивитися помилку в збірці?", [option])]);
        await new OllamaAiProvider(new Factory(handler), new(), new StubNormalizer(resolution), allowAmbiguous: false)
            .GenerateAsync(Request("uk-UA") with { Text = original }, TestContext.Current.CancellationToken);
    }

    [Theory]
    [InlineData("uk-UA", "Привіт")]
    [InlineData("pl-PL", "Cześć")]
    [InlineData("en-US", "Hello")]
    public async Task SendsOneTurnWithSchemaAndValidatesReply(string locale, string text)
    {
        var token = TestContext.Current.CancellationToken;
        using var handler = new Handler(async (message, ct) =>
        {
            Assert.Equal(HttpMethod.Post, message.Method);
            Assert.Equal("http://127.0.0.1:11434/api/chat", message.RequestUri?.AbsoluteUri);
            using var json = JsonDocument.Parse(await message.Content!.ReadAsStringAsync(ct));
            var root = json.RootElement;
            Assert.Equal("qwen3:8b", root.GetProperty("model").GetString());
            Assert.False(root.GetProperty("stream").GetBoolean());
            Assert.False(root.GetProperty("think").GetBoolean());
            Assert.False(root.TryGetProperty("tools", out _));
            var messages = root.GetProperty("messages");
            Assert.Equal(2, messages.GetArrayLength());
            Assert.Equal("system", messages[0].GetProperty("role").GetString());
            Assert.Contains(locale switch { "uk-UA" => "грамотною українською", "pl-PL" => "poprawną polszczyzną", _ => "natural English" },
                messages[0].GetProperty("content").GetString());
            Assert.Contains(locale switch { "uk-UA" => "не знаєш погоди", "pl-PL" => "nie znasz pogody", _ => "do not know the weather" },
                messages[0].GetProperty("content").GetString());
            Assert.False(root.GetProperty("options").TryGetProperty("num_gpu", out _));
            Assert.Equal(0.4, root.GetProperty("options").GetProperty("temperature").GetDouble());
            Assert.Equal("user", messages[1].GetProperty("role").GetString());
            Assert.Equal(Request(locale).Text, messages[1].GetProperty("content").GetString());
            Assert.Contains(locale switch { "uk-UA" => "без жартів та іронії", "pl-PL" => "bez żartów i ironii", _ => "without jokes or irony" },
                messages[0].GetProperty("content").GetString());
            var format = root.GetProperty("format");
            Assert.False(format.GetProperty("additionalProperties").GetBoolean());
            Assert.Equal(locale, format.GetProperty("properties").GetProperty("locale").GetProperty("enum")[0].GetString());
            return Response(Envelope(JsonSerializer.Serialize(new { text, locale, emotion = "happy" })));
        });
        var provider = new OllamaAiProvider(new Factory(handler), new());
        var reply = await provider.GenerateAsync(Request(locale), token);
        Assert.Equal(text, reply.Text);
        Assert.Equal(locale, reply.Locale);
        Assert.Equal(Emotion.Happy, reply.Emotion);
        Assert.Equal(1, handler.Calls);
    }

    [Theory]
    [InlineData("qwen3.5:9b")]
    [InlineData("gemma3:12b")]
    [InlineData("aya-expanse:8b")]
    [InlineData("gemma4:26b-a4b-it-qat")]
    public void ApprovedLocalModelsAreAccepted(string model)
    {
        Assert.Equal("http://127.0.0.1:11435/", new OllamaOptions
        {
            BaseUrl = "http://127.0.0.1:11435", Model = model
        }.Validate().AbsoluteUri);
    }

    [Theory]
    [InlineData("not json")]
    [InlineData("{\"text\":\"hello\",\"locale\":\"pl-PL\",\"emotion\":\"neutral\"}")]
    [InlineData("{\"text\":\"hello\",\"locale\":\"en-US\",\"emotion\":\"angry\"}")]
    [InlineData("{\"text\":\" \" ,\"locale\":\"en-US\",\"emotion\":\"neutral\"}")]
    [InlineData("{\"text\":\"hello\",\"locale\":\"en-US\",\"emotion\":\"neutral\",\"motion\":true}")]
    [InlineData("{\"text\":\"hello\",\"text\":\"again\",\"locale\":\"en-US\",\"emotion\":\"neutral\"}")]
    public async Task InvalidPayloadIsRejected(string payload)
    {
        using var handler = new Handler((_, _) => Task.FromResult(Response(Envelope(payload))));
        var provider = new OllamaAiProvider(new Factory(handler), new());
        await Assert.ThrowsAsync<AiProviderException>(() => provider.GenerateAsync(Request(), TestContext.Current.CancellationToken));
        Assert.Equal(1, handler.Calls);
    }

    [Fact]
    public async Task HumorInstructionsAreEnabledOnlyWhenAllowed()
    {
        using var handler = new Handler(async (message, ct) =>
        {
            using var json = JsonDocument.Parse(await message.Content!.ReadAsStringAsync(ct));
            var prompt = json.RootElement.GetProperty("messages")[0].GetProperty("content").GetString();
            Assert.Contains("One sharp line is enough", prompt);
            Assert.DoesNotContain("without jokes or irony", prompt);
            return Response(Envelope("""{"text":"Hello","locale":"en-US","emotion":"happy"}"""));
        });
        await new OllamaAiProvider(new Factory(handler), new()).GenerateAsync(Request() with { AllowHumor = true },
            TestContext.Current.CancellationToken);
    }

    [Fact]
    public async Task WrongWritingSystemIsCorrectedOnce()
    {
        var calls = 0;
        using var handler = new Handler(async (message, ct) =>
        {
            calls++;
            using var json = JsonDocument.Parse(await message.Content!.ReadAsStringAsync(ct));
            var prompt = json.RootElement.GetProperty("messages")[0].GetProperty("content").GetString();
            if (calls == 2) Assert.Contains("Do not transliterate", prompt);
            var text = calls == 1 ? "Prisutni, Companion na poslu." : "Привіт! Я на зв’язку.";
            return Response(Envelope(JsonSerializer.Serialize(new { text, locale = "uk-UA", emotion = "neutral" })));
        });
        var result = await new OllamaAiProvider(new Factory(handler), new())
            .GenerateAsync(Request("uk-UA"), TestContext.Current.CancellationToken);
        Assert.Equal("Привіт! Я на зв’язку.", result.Text);
        Assert.Equal(2, calls);
    }

    [Theory]
    [InlineData("Ученые считают, что осьминоги имеют три сердца: одно качает кровь ко всем органам, а два — к жабрам.")]
    [InlineData("Привет! Как у тебя дела?")]
    [InlineData("Мед не портится, потому что в нем мало воды.")]
    [InlineData("Вучоныя лічаць, што васьміногі маюць тры сэрцы.")]
    [InlineData("Прывітанне! Я магу дапамагчы.")]
    [InlineData("Привіт! Я тут, чтобы допомогти.")]
    [InlineData("Он ўжо тут.")]
    public async Task RussianOrBelarusianReplyIsCorrected(string blocked)
    {
        const string expected = "Восьминоги мають три серця.";
        var texts = new Queue<string>([blocked, expected]);
        using var handler = new Handler((_, _) => Task.FromResult(Response(
            Envelope(JsonSerializer.Serialize(new { text = texts.Dequeue(), locale = "uk-UA", emotion = "neutral" })))));
        var result = await new OllamaAiProvider(new Factory(handler), new())
            .GenerateAsync(Request("uk-UA"), TestContext.Current.CancellationToken);
        Assert.Equal(expected, result.Text);
        Assert.Equal(2, handler.Calls);
    }

    [Theory]
    [InlineData("Вона добра, вже й уже пізно, а потім буде цікаво.")]
    [InlineData("Мед не псується, тому що води там мало.")]
    [InlineData("Вода тече туди, куди веде рельєф, а не навпаки.")]
    [InlineData("Готово! Перезапусти сервер.")]
    public async Task GoodUkrainianIsNotCorrected(string text)
    {
        using var handler = new Handler((_, _) => Task.FromResult(Response(
            Envelope(JsonSerializer.Serialize(new { text, locale = "uk-UA", emotion = "neutral" })))));
        await new OllamaAiProvider(new Factory(handler), new())
            .GenerateAsync(Request("uk-UA"), TestContext.Current.CancellationToken);
        Assert.Equal(1, handler.Calls);
    }

    [Theory]
    [InlineData("uk-UA")]
    [InlineData("pl-PL")]
    [InlineData("en-US")]
    public async Task BlockedLanguageIsNeverReturned(string locale)
    {
        using var handler = new Handler((_, _) => Task.FromResult(Response(
            Envelope(JsonSerializer.Serialize(new { text = "Hello, это кот.", locale, emotion = "neutral" })))));
        await Assert.ThrowsAsync<AiProviderException>(() => new OllamaAiProvider(new Factory(handler), new())
            .GenerateAsync(Request(locale), TestContext.Current.CancellationToken));
        Assert.Equal(3, handler.Calls);
    }

    [Fact]
    public async Task RepeatedWrongWritingSystemIsRejected()
    {
        using var handler = new Handler((_, _) => Task.FromResult(Response(
            Envelope("""{"text":"Prisutni, Companion na poslu.","locale":"uk-UA","emotion":"neutral"}"""))));
        await Assert.ThrowsAsync<AiProviderException>(() => new OllamaAiProvider(new Factory(handler), new())
            .GenerateAsync(Request("uk-UA"), TestContext.Current.CancellationToken));
        Assert.Equal(3, handler.Calls);
    }

    [Fact]
    public async Task UkrainianReplyCanIncludeCodeExamples()
    {
        using var handler = new Handler((_, _) => Task.FromResult(Response(
            Envelope("""{"text":"Запусти команду: `git status --short`","locale":"uk-UA","emotion":"neutral"}"""))));
        var result = await new OllamaAiProvider(new Factory(handler), new())
            .GenerateAsync(Request("uk-UA"), TestContext.Current.CancellationToken);
        Assert.Contains("git status", result.Text);
        Assert.Equal(1, handler.Calls);
    }

    [Fact]
    public async Task ProfileAndMoodShapeToneWithoutOverridingHumorControl()
    {
        var prompts = new List<string>();
        using var handler = new Handler(async (message, ct) =>
        {
            using var json = JsonDocument.Parse(await message.Content!.ReadAsStringAsync(ct));
            prompts.Add(json.RootElement.GetProperty("messages")[0].GetProperty("content").GetString()!);
            return Response(Envelope("""{"text":"Hello","locale":"en-US","emotion":"neutral"}"""));
        });
        var provider = new OllamaAiProvider(new Factory(handler), new());
        var request = Request() with { AllowHumor = true, Mood = 20 };
        await provider.GenerateAsync(request, TestContext.Current.CancellationToken);
        await provider.GenerateAsync(request with
        {
            AllowHumor = false, Mood = 85,
            Personality = request.Personality with { Friendliness = 10, Care = 10, Humor = 100, Talkativeness = 90 }
        }, TestContext.Current.CancellationToken);
        Assert.Contains("No sarcasm", prompts[0]);
        Assert.Contains("quieter than usual", prompts[0]);
        Assert.Contains("reserved and polite", prompts[1]);
        Assert.Contains("Explain in detail", prompts[1]);
        Assert.Contains("high spirits", prompts[1]);
        Assert.Contains("without jokes or irony", prompts[1]);
        Assert.DoesNotContain("One sharp line is enough", prompts[1]);
    }

    [Fact]
    public async Task UkrainianHumorRespectsMood()
    {
        var prompts = new List<string>();
        using var handler = new Handler(async (message, ct) =>
        {
            using var json = JsonDocument.Parse(await message.Content!.ReadAsStringAsync(ct));
            prompts.Add(json.RootElement.GetProperty("messages")[0].GetProperty("content").GetString()!);
            return Response(Envelope("""{"text":"На зв’язку.","locale":"uk-UA","emotion":"neutral"}"""));
        });
        var request = Request("uk-UA") with { AllowHumor = true, Mood = 70 };
        var provider = new OllamaAiProvider(new Factory(handler), new());
        await provider.GenerateAsync(request, TestContext.Current.CancellationToken);
        await provider.GenerateAsync(request with { Mood = 20 }, TestContext.Current.CancellationToken);
        Assert.Contains("На підколку відповідаєш підколкою", prompts[0]);
        Assert.Contains("жодних жартів, лише тепло", prompts[0]);
        Assert.Contains("Без ущипливості", prompts[1]);
        Assert.DoesNotContain("підколкою", prompts[1]);
    }

    private static async Task<List<JsonElement>> Capture(AiDialogRequest request, OllamaOptions options, params string[] replies)
    {
        var bodies = new List<JsonElement>();
        var queue = new Queue<string>(replies);
        using var handler = new Handler(async (message, ct) =>
        {
            using var json = JsonDocument.Parse(await message.Content!.ReadAsStringAsync(ct));
            bodies.Add(json.RootElement.Clone());
            return Response(Envelope(queue.Dequeue()));
        });
        await new OllamaAiProvider(new Factory(handler), options).GenerateAsync(request, TestContext.Current.CancellationToken);
        return bodies;
    }

    private static string Reply(string text) => JsonSerializer.Serialize(new { text, locale = "uk-UA", emotion = "neutral" });

    [Theory]
    [InlineData("Скільки буде 7 помножити на 8?")]
    [InlineData("Якщо післязавтра п'ятниця, який день був учора?")]
    [InlineData("Поясни, в чому тут жарт.")]
    public async Task ThinksBeforeAnsweringAndHidesTheThought(string text)
    {
        const string answer = "Ось відповідь.";
        using var handler = new Handler(async (message, ct) =>
        {
            using var json = JsonDocument.Parse(await message.Content!.ReadAsStringAsync(ct));
            var properties = json.RootElement.GetProperty("format").GetProperty("properties").EnumerateObject().Select(item => item.Name);
            Assert.Equal(["thought", "text", "locale", "emotion"], properties);
            return Response(Envelope(JsonSerializer.Serialize(new { thought = "Таємна думка.", text = answer, locale = "uk-UA", emotion = "neutral" })));
        });
        var reply = await new OllamaAiProvider(new Factory(handler), new())
            .GenerateAsync(Request("uk-UA") with { Text = text }, TestContext.Current.CancellationToken);
        Assert.Equal(answer, reply.Text);
        Assert.Equal(1, handler.Calls);
    }

    [Fact]
    public async Task FailedThoughtFallsBackToTheQuickAnswer()
    {
        var bodies = await Capture(Request("uk-UA") with { Text = "Скільки буде 7 на 8?" }, new(), "not json", Reply("56."));
        Assert.Equal(2, bodies.Count);
        Assert.False(bodies[1].GetProperty("format").GetProperty("properties").TryGetProperty("thought", out _));
    }

    [Fact]
    public void GpuShareIsReadFromTheLauncherSetting()
    {
        var configuration = new ConfigurationBuilder().AddInMemoryCollection(
            [new("Ai:Ollama:Model", "gemma4:26b-a4b-it-qat"), new("Ai:Ollama:GpuLayers", "18")]).Build();
        var options = configuration.GetSection("Ai:Ollama").Get<OllamaOptions>()!;
        options.Validate();
        Assert.Equal(18, options.GpuLayers);
    }

    [Fact]
    public async Task SendsTheChosenGpuShare()
    {
        var bodies = await Capture(Request("uk-UA"), new() { GpuLayers = 18 }, Reply("Добре."));
        Assert.Equal(18, bodies[0].GetProperty("options").GetProperty("num_gpu").GetInt32());
    }

    [Theory]
    [InlineData("Це ліiteral одна кома.", 2)]
    [InlineData("Живий, хоч моїCircuits бурчать.", 2)]
    [InlineData("Дивлюся з вищою नैतिक.", 2)]
    [InlineData("Відкрий файл у форматі PDFу.", 1)]
    [InlineData("Запусти Python-скрипт на GitHub.", 1)]
    public async Task BrokenWordIsWrittenAgain(string text, int calls)
    {
        var bodies = await Capture(Request("uk-UA"), new(), Reply(text), Reply("Готово."));
        Assert.Equal(calls, bodies.Count);
    }

    [Theory]
    [InlineData("Розкажи анекдот.", true, true)]
    [InlineData("Знаєш якийсь жарт про лікаря?", true, true)]
    [InlineData("Розкажи анекдот.", false, false)]
    [InlineData("Не розповідай жарт.", true, false)]
    [InlineData("Поясни жарт.", true, false)]
    [InlineData("Розкажи жарт про космос.", true, false)]
    [InlineData("Як справи?", true, false)]
    public async Task OffersATestedJokeOnlyWhenAsked(string text, bool humor, bool expected)
    {
        var reply = JsonSerializer.Serialize(new { text = "Готово.", locale = "uk-UA", emotion = "neutral" });
        var bodies = await Capture(Request("uk-UA") with { Text = text, AllowHumor = humor }, new(), reply,
            reply);
        Assert.Equal(expected, bodies[^1].GetProperty("messages")[0].GetProperty("content").GetString()!.Contains("просить жарт", StringComparison.Ordinal));
    }

    [Fact]
    public void DoesNotRepeatAJokeOfThisConversation()
    {
        var request = Request("uk-UA") with
        {
            Text = "Давай інший, про котів.", AllowHumor = true,
            History = [new("Розкажи анекдот про кота.", "Мій кіт учора впіймав мишу! Довелося купити нову, бездротову.")]
        };
        for (var sample = 0; sample < 4; sample++)
            Assert.StartsWith("Кіт розбудив мене", LocalJokes.Select(request, sample));
    }

    [Fact]
    public async Task SendsExplicitHistoryBeforeCurrentMessage()
    {
        using var handler = new Handler(async (message, ct) =>
        {
            using var json = JsonDocument.Parse(await message.Content!.ReadAsStringAsync(ct));
            var messages = json.RootElement.GetProperty("messages");
            Assert.Equal(4, messages.GetArrayLength());
            Assert.Equal("user", messages[1].GetProperty("role").GetString());
            Assert.Equal("Previous question", messages[1].GetProperty("content").GetString());
            Assert.Equal("assistant", messages[2].GetProperty("role").GetString());
            Assert.Equal("Previous answer", messages[2].GetProperty("content").GetString());
            Assert.Equal(Request().Text, messages[3].GetProperty("content").GetString());
            return Response(Envelope("""{"text":"Hello","locale":"en-US","emotion":"neutral"}"""));
        });
        var provider = new OllamaAiProvider(new Factory(handler), new());
        await provider.GenerateAsync(Request() with { History = [new("Previous question", "Previous answer")] },
            TestContext.Current.CancellationToken);
    }

    [Fact]
    public async Task OversizedTextAndBodyAreRejected()
    {
        var token = TestContext.Current.CancellationToken;
        foreach (var body in new[]
        {
            Envelope(JsonSerializer.Serialize(new { text = new string('x', 601), locale = "en-US", emotion = "neutral" })),
            new string('x', 32769)
        })
        {
            using var handler = new Handler((_, _) => Task.FromResult(Response(body)));
            await Assert.ThrowsAsync<AiProviderException>(() => new OllamaAiProvider(new Factory(handler), new()).GenerateAsync(Request(), token));
        }
    }

    [Theory]
    [InlineData("{}")]
    [InlineData("{\"done\":false,\"message\":{}}")]
    [InlineData("{\"done\":true,\"done_reason\":\"length\",\"message\":{\"role\":\"assistant\",\"content\":\"{}\"}}")]
    [InlineData("{\"done\":true,\"message\":{\"role\":\"assistant\",\"content\":\"{}\",\"tool_calls\":[{}]}}")]
    public async Task InvalidEnvelopeIsRejected(string envelope)
    {
        using var handler = new Handler((_, _) => Task.FromResult(Response(envelope)));
        await Assert.ThrowsAsync<AiProviderException>(() => new OllamaAiProvider(new Factory(handler), new()).GenerateAsync(Request(), TestContext.Current.CancellationToken));
    }

    [Theory]
    [InlineData(HttpStatusCode.ServiceUnavailable)]
    [InlineData(HttpStatusCode.Redirect)]
    [InlineData(HttpStatusCode.NotFound)]
    public async Task HttpFailureIsSanitizedAndNotRetried(HttpStatusCode status)
    {
        using var handler = new Handler((_, _) => Task.FromResult(Response("private error", status)));
        var exception = await Assert.ThrowsAsync<AiProviderException>(() => new OllamaAiProvider(new Factory(handler), new()).GenerateAsync(Request(), TestContext.Current.CancellationToken));
        Assert.DoesNotContain("private error", exception.Message);
        Assert.Equal(1, handler.Calls);
    }

    [Fact]
    public async Task UnavailableRuntimeIsSanitized()
    {
        using var handler = new Handler((_, _) => throw new HttpRequestException("private error"));
        var exception = await Assert.ThrowsAsync<AiProviderException>(() => new OllamaAiProvider(new Factory(handler), new()).GenerateAsync(Request(), TestContext.Current.CancellationToken));
        Assert.DoesNotContain("private error", exception.Message);
    }

    [Fact]
    public async Task CallerCancellationPropagates()
    {
        using var source = CancellationTokenSource.CreateLinkedTokenSource(TestContext.Current.CancellationToken);
        using var handler = new Handler(async (_, ct) =>
        {
            source.Cancel();
            await Task.Delay(Timeout.InfiniteTimeSpan, ct);
            return Response("unreachable");
        });
        await Assert.ThrowsAnyAsync<OperationCanceledException>(() => new OllamaAiProvider(new Factory(handler), new()).GenerateAsync(Request(), source.Token));
    }

    [Theory]
    [InlineData("http://192.168.1.1:11434", "qwen3:8b", 30)]
    [InlineData("http://localhost:11434", "qwen3:8b", 30)]
    [InlineData("http://127.0.0.1:11434/api", "qwen3:8b", 30)]
    [InlineData("http://127.0.0.1:11434", "qwen3:cloud", 30)]
    [InlineData("http://127.0.0.1:11434", "qwen3:8b", 31)]
    public void InvalidConfigurationFailsClosed(string url, string model, int timeout) =>
        Assert.Throws<InvalidOperationException>(() => new OllamaOptions { BaseUrl = url, Model = model, TimeoutSeconds = timeout }.Validate());

    [Theory]
    [InlineData("uk-UA", "А чому так відбувається?", true, true)]
    [InlineData("pl-PL", "Czy to prawda?", true, true)]
    [InlineData("en-US", "Are you sure?", true, true)]
    [InlineData("uk-UA", "А чому так відбувається?", false, false)]
    [InlineData("en-US", "Why is the sky blue?", true, false)]
    public async Task ReassessesOnlyShortFollowUpsWithHistory(string locale, string text, bool history, bool review)
    {
        const string previous = "Unverified \"quote\"";
        using var handler = new Handler(async (message, ct) =>
        {
            using var json = JsonDocument.Parse(await message.Content!.ReadAsStringAsync(ct));
            var root = json.RootElement;
            var messages = root.GetProperty("messages");
            Assert.DoesNotContain("Unverified", messages[0].GetProperty("content").GetString());
            var latest = messages[messages.GetArrayLength() - 1];
            Assert.Equal("user", latest.GetProperty("role").GetString());
            if (review)
            {
                Assert.Equal(2, messages.GetArrayLength());
                Assert.Equal(0.25, root.GetProperty("options").GetProperty("temperature").GetDouble());
                using var data = JsonDocument.Parse(latest.GetProperty("content").GetString()!);
                Assert.Equal(previous, data.RootElement.GetProperty("unverifiedReply").GetString());
                Assert.Equal(text, data.RootElement.GetProperty("userFollowUp").GetString());
            }
            else Assert.Equal(text, latest.GetProperty("content").GetString());
            var thoughtful = root.GetProperty("format").GetProperty("properties").TryGetProperty("thought", out _);
            Assert.False(review && thoughtful);
            return Response(Envelope(thoughtful ? JsonSerializer.Serialize(new { thought = "Hm.", text = "OK", locale, emotion = "neutral" })
                : JsonSerializer.Serialize(new { text = "OK", locale, emotion = "neutral" })));
        });
        var request = Request(locale) with { Text = text, History = history ? [new("Question", previous)] : null };
        await new OllamaAiProvider(new Factory(handler), new()).GenerateAsync(request, TestContext.Current.CancellationToken);
        Assert.Equal(1, handler.Calls);
    }

    [Theory]
    [InlineData("uk-UA", "Розкажи щось цікаве про космос.", true)]
    [InlineData("uk-UA", "Розкажи жарт про космос.", false)]
    [InlineData("uk-UA", "Розкажи щось цікаве про чорні діри в космосі.", false)]
    [InlineData("en-US", "Tell a funny joke about the rings of Saturn.", false)]
    [InlineData("uk-UA", "Як виправити помилку збірки?", false)]
    [InlineData("pl-PL", "Powiedz coś ciekawego o kosmosie.", true)]
    [InlineData("en-US", "Tell me an interesting fact about Saturn.", true)]
    [InlineData("en-US", "Tell me something interesting about databases.", false)]
    public async Task AttachesLocalEvidenceOnlyForMatchingTopics(string locale, string text, bool expected)
    {
        using var handler = new Handler(async (message, ct) =>
        {
            using var json = JsonDocument.Parse(await message.Content!.ReadAsStringAsync(ct));
            var messages = json.RootElement.GetProperty("messages");
            var prompt = messages[0].GetProperty("content").GetString()!;
            Assert.Equal(expected, prompt.Contains("offline reference", StringComparison.Ordinal));
            Assert.Equal(text, messages[1].GetProperty("content").GetString());
            return Response(Envelope(JsonSerializer.Serialize(new { text = "OK", locale, emotion = "neutral" })));
        });
        await new OllamaAiProvider(new Factory(handler), new()).GenerateAsync(Request(locale) with { Text = text },
            TestContext.Current.CancellationToken);
    }

    [Fact]
    public async Task RechecksUnsupportedVacuumClaimWithLocalEvidence()
    {
        using var handler = new Handler(async (message, ct) =>
        {
            using var json = JsonDocument.Parse(await message.Content!.ReadAsStringAsync(ct));
            var system = json.RootElement.GetProperty("messages")[0].GetProperty("content").GetString();
            Assert.Contains("NASA", system);
            Assert.DoesNotContain("Unverified", system);
            return Response(Envelope("""{"text":"Помилився.","locale":"uk-UA","emotion":"neutral"}"""));
        });
        var request = Request("uk-UA") with
        {
            Text = "А чому так відбувається?",
            History = [new("Космос", "Unverified: на Місяці очі можуть луснути через різницю тиску.")]
        };
        await new OllamaAiProvider(new Factory(handler), new()).GenerateAsync(request, TestContext.Current.CancellationToken);
    }

    [Theory]
    [InlineData("Дождь падает потому, что капли в облаках становятся тяжелыми.", true)]
    [InlineData("Дощ падає, тому що краплі в хмарі ростуть.", false)]
    [InlineData("У коді є змінна `count`.", false)]
    public async Task RetriesRussianProseForUkrainian(string first, bool retry)
    {
        var calls = 0;
        using var handler = new Handler((message, ct) =>
        {
            calls++;
            var text = calls == 1 ? first : "Дощ падає, бо краплі ростуть.";
            return Task.FromResult(Response(Envelope(JsonSerializer.Serialize(
                new { text, locale = "uk-UA", emotion = "neutral" }))));
        });
        var reply = await new OllamaAiProvider(new Factory(handler), new())
            .GenerateAsync(Request("uk-UA"), TestContext.Current.CancellationToken);
        Assert.Equal(retry ? 2 : 1, calls);
        Assert.Equal(retry ? "Дощ падає, бо краплі ростуть." : first, reply.Text);
    }

    [Fact]
    public async Task RepeatedRussianReplyFailsClosed()
    {
        using var handler = new Handler((message, ct) => Task.FromResult(Response(Envelope(
            JsonSerializer.Serialize(new { text = "Дождь падает потому, что капли растут.", locale = "uk-UA", emotion = "neutral" })))));
        await Assert.ThrowsAsync<AiProviderException>(() => new OllamaAiProvider(new Factory(handler), new())
            .GenerateAsync(Request("uk-UA"), TestContext.Current.CancellationToken));
        Assert.Equal(3, handler.Calls);
    }

    [Theory]
    [InlineData(true)]
    [InlineData(false)]
    public async Task RetriesIncompleteProseOnce(bool recovers)
    {
        var calls = 0;
        using var handler = new Handler((message, ct) =>
        {
            calls++;
            var text = calls > 1 && recovers
                ? "Перевір журнал збірки."
                : "Перевір журнал збірки та зверни увагу на";
            return Task.FromResult(Response(Envelope(JsonSerializer.Serialize(
                new { text, locale = "uk-UA", emotion = "neutral" }))));
        });
        var provider = new OllamaAiProvider(new Factory(handler), new());
        if (recovers)
        {
            var reply = await provider.GenerateAsync(Request("uk-UA"), TestContext.Current.CancellationToken);
            Assert.Equal("Перевір журнал збірки.", reply.Text);
        }
        else
            await Assert.ThrowsAsync<AiProviderException>(() =>
                provider.GenerateAsync(Request("uk-UA"), TestContext.Current.CancellationToken));
        Assert.Equal(2, handler.Calls);
    }

    private sealed class Factory(Handler handler) : IHttpClientFactory
    {
        public HttpClient CreateClient(string name) => new(handler, disposeHandler: false);
    }

    private sealed class Handler(Func<HttpRequestMessage, CancellationToken, Task<HttpResponseMessage>> send) : HttpMessageHandler
    {
        public int Calls { get; private set; }

        protected override Task<HttpResponseMessage> SendAsync(HttpRequestMessage request, CancellationToken cancellationToken)
        {
            Calls++;
            return send(request, cancellationToken);
        }
    }
}
