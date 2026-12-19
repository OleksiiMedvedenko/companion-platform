using System.Net;
using System.Text;
using System.Text.Json;
using Companion.Application.Dialog;
using Companion.Domain.Behavior;
using Companion.Host.Providers;
using Xunit;

namespace Companion.Tests.Host;

public sealed class OllamaAiProviderTests
{
    private static AiDialogRequest Request(string locale = "en-US") =>
        new("Explain gravity briefly.", locale, new(), false);

    private static string Envelope(string content) => JsonSerializer.Serialize(new
    {
        done = true,
        done_reason = "stop",
        message = new { role = "assistant", content }
    });

    private static HttpResponseMessage Response(string body, HttpStatusCode status = HttpStatusCode.OK) =>
        new(status) { Content = new StringContent(body, Encoding.UTF8, "application/json") };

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
            Assert.Contains(locale switch { "uk-UA" => "Ukrainian", "pl-PL" => "Polish", _ => "English" },
                messages[0].GetProperty("content").GetString());
            Assert.Contains("Greet only when greeting is appropriate", messages[0].GetProperty("content").GetString());
            Assert.Equal("user", messages[1].GetProperty("role").GetString());
            Assert.Equal(Request(locale).Text, messages[1].GetProperty("content").GetString());
            Assert.Contains("without jokes, irony or sarcasm", messages[0].GetProperty("content").GetString());
            Assert.DoesNotContain("Be witty when it fits", messages[0].GetProperty("content").GetString());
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
            Assert.Contains("Be witty when it fits", prompt);
            Assert.DoesNotContain("without jokes, irony or sarcasm", prompt);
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
            var text = calls == 1 ? "Prisutni, KoKo na poslu." : "Привіт! Я на зв’язку.";
            return Response(Envelope(JsonSerializer.Serialize(new { text, locale = "uk-UA", emotion = "neutral" })));
        });
        var result = await new OllamaAiProvider(new Factory(handler), new())
            .GenerateAsync(Request("uk-UA"), TestContext.Current.CancellationToken);
        Assert.Equal("Привіт! Я на зв’язку.", result.Text);
        Assert.Equal(2, calls);
    }

    [Fact]
    public async Task RepeatedWrongWritingSystemIsRejected()
    {
        using var handler = new Handler((_, _) => Task.FromResult(Response(
            Envelope("""{"text":"Prisutni, KoKo na poslu.","locale":"uk-UA","emotion":"neutral"}"""))));
        await Assert.ThrowsAsync<AiProviderException>(() => new OllamaAiProvider(new Factory(handler), new())
            .GenerateAsync(Request("uk-UA"), TestContext.Current.CancellationToken));
        Assert.Equal(2, handler.Calls);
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
            Personality = request.Personality with { Friendliness = 10, Humor = 100, Talkativeness = 90 }
        }, TestContext.Current.CancellationToken);
        Assert.Contains("Keep sarcasm subtle", prompts[0]);
        Assert.Contains("Keep humor subtle", prompts[0]);
        Assert.Contains("Be cordial", prompts[1]);
        Assert.Contains("Explain in detail", prompts[1]);
        Assert.Contains("without jokes, irony or sarcasm", prompts[1]);
        Assert.DoesNotContain("Be witty when it fits", prompts[1]);
        Assert.DoesNotContain("bilingual wordplay", prompts[1]);
    }

    [Fact]
    public async Task UkrainianHumorAllowsWordplayAndRespectsMood()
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
        Assert.Contains("bilingual wordplay", prompts[0]);
        Assert.Contains("serious answer", prompts[0]);
        Assert.Contains("Keep sarcasm subtle", prompts[1]);
        Assert.DoesNotContain("dry, sharp", prompts[1]);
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
