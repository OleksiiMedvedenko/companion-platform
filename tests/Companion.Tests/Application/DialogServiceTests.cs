using Companion.Application.Dialog;
using Companion.Application.Simulation;
using Companion.Domain.Behavior;
using Companion.Domain.Dialog;
using Companion.Host.Providers;
using Xunit;

namespace Companion.Tests.Application;

public sealed class DialogServiceTests
{
    private static DialogInput Input(string? tutor = null, bool humor = true, string? previous = null) =>
        new(Guid.NewGuid(), "Hello, how are you?", LanguageMode.Auto, tutor, previous, humor);

    private static SimulationService Simulation() => new(new(), TimeProvider.System);

    private static DialogService Service(IAiProvider provider, SimulationService simulation) =>
        new(provider, new(), new(), simulation);

    private static void Control(SimulationService simulation, PetEventKind kind, CancellationToken token) =>
        simulation.Process(new(Guid.NewGuid(), Guid.NewGuid(), DateTimeOffset.UtcNow, kind), token);

    [Theory]
    [InlineData(LanguageMode.Ukrainian, "uk-UA")]
    [InlineData(LanguageMode.Polish, "pl-PL")]
    [InlineData(LanguageMode.English, "en-US")]
    public async Task FakeProviderRepliesInSelectedLanguage(LanguageMode mode, string locale)
    {
        using var service = Service(new FakeAiProvider(), Simulation());
        var input = Input() with { Mode = mode };
        var result = await service.ReplyAsync(input, TestContext.Current.CancellationToken);
        Assert.Equal(DialogOutcome.Completed, result.Outcome);
        Assert.Equal(locale, result.Language.Locale);
        Assert.Equal("fake", result.Provider);
        Assert.Equal("guest", result.PrivacyMode);
        Assert.Equal(input.CorrelationId, result.CorrelationId);
        Assert.False(string.IsNullOrWhiteSpace(result.Text));
        Assert.Equal(Emotion.Happy, result.Emotion);
    }

    [Fact]
    public async Task HurtfulWordsSpoilTheMoodAndEndInTears()
    {
        var simulation = Simulation();
        var provider = new StubProvider((request, _) =>
            Task.FromResult(new AiDialogReply("That hurts.", request.Locale, Emotion.Happy, true)));
        using var service = new DialogService(provider, new(), new(), simulation, random: new Random(4));
        var faces = new List<Emotion>();
        for (var i = 0; i < 40; i++)
            faces.Add((await service.ReplyAsync(Input(), TestContext.Current.CancellationToken)).Emotion!.Value);
        Assert.Equal(0, simulation.GetState().Mood);
        Assert.DoesNotContain(faces, face => face is Emotion.Happy or Emotion.Neutral);
        Assert.InRange(faces.Count(face => face == Emotion.Crying), 28, 39);
    }

    [Theory]
    [InlineData(80, 0, 0)]
    [InlineData(50, 120, 280)]
    [InlineData(20, 700, 900)]
    public void TheMoodDecidesAboutTears(int mood, int least, int most)
    {
        var random = new Random(7);
        var faces = Enumerable.Range(0, 1000).Select(_ => HurtPolicy.Select(mood, random)).ToList();
        Assert.InRange(faces.Count(face => face == Emotion.Crying), least, most);
        Assert.Contains(Emotion.Angry, faces);
        Assert.Contains(Emotion.Offended, faces);
    }

    [Theory]
    [InlineData(null, false)]
    [InlineData("pl-PL", true)]
    public async Task HumorOverrideAndTutorModeUseNeutralTone(string? tutor, bool humor)
    {
        using var service = Service(new FakeAiProvider(), Simulation());
        var result = await service.ReplyAsync(Input(tutor, humor), TestContext.Current.CancellationToken);
        Assert.Equal(DialogOutcome.Completed, result.Outcome);
        Assert.Equal(Emotion.Neutral, result.Emotion);
    }

    [Theory]
    [InlineData(PetEventKind.Stop)]
    [InlineData(PetEventKind.Mute)]
    public async Task ControlsSuppressProviderCall(PetEventKind kind)
    {
        var token = TestContext.Current.CancellationToken;
        var simulation = Simulation();
        Control(simulation, kind, token);
        var provider = new StubProvider((_, _) => throw new InvalidOperationException("Provider must not run."));
        using var service = Service(provider, simulation);
        var result = await service.ReplyAsync(Input(), token);
        Assert.Equal(DialogOutcome.Suppressed, result.Outcome);
        Assert.Null(result.Text);
        Assert.Null(result.Emotion);
    }

    [Theory]
    [InlineData(PetEventKind.Stop, PetEventKind.Resume)]
    [InlineData(PetEventKind.Mute, PetEventKind.Unmute)]
    public async Task ControlCycleDiscardsInFlightReply(PetEventKind first, PetEventKind second)
    {
        var token = TestContext.Current.CancellationToken;
        var simulation = Simulation();
        var provider = new StubProvider((request, ct) =>
        {
            Control(simulation, first, ct);
            Control(simulation, second, ct);
            return Task.FromResult(new AiDialogReply("Late reply", request.Locale, Emotion.Happy));
        });
        using var service = Service(provider, simulation);
        var result = await service.ReplyAsync(Input(), token);
        Assert.Equal(DialogOutcome.Suppressed, result.Outcome);
        Assert.Null(result.Text);
        Assert.True(simulation.GetDialogPermission().Allowed);
    }

    [Theory]
    [InlineData("wrong locale", "pl-PL", Emotion.Happy)]
    [InlineData(" ", "en-US", Emotion.Happy)]
    [InlineData("invalid emotion", "en-US", (Emotion)999)]
    public async Task InvalidProviderReplyUsesLocalizedFallback(string text, string locale, Emotion emotion)
    {
        using var service = Service(new StubProvider((_, _) => Task.FromResult(new AiDialogReply(text, locale, emotion))), Simulation());
        var result = await service.ReplyAsync(Input(), TestContext.Current.CancellationToken);
        Assert.Equal(DialogOutcome.Fallback, result.Outcome);
        Assert.Equal("en-US", result.Language.Locale);
        Assert.Equal(Emotion.Neutral, result.Emotion);
        Assert.NotEqual(text, result.Text);
    }

    [Fact]
    public async Task ProviderFailureDoesNotExposeDetails()
    {
        using var service = Service(new StubProvider((_, _) => throw new AiProviderException("private error detail")), Simulation());
        var result = await service.ReplyAsync(Input(), TestContext.Current.CancellationToken);
        Assert.Equal(DialogOutcome.Fallback, result.Outcome);
        Assert.Equal("I cannot reply right now. Please try again.", result.Text);
    }

    [Fact]
    public async Task OversizedReplyIsRejected()
    {
        using var service = Service(new StubProvider((request, _) => Task.FromResult(
            new AiDialogReply(new string('x', DialogService.MaximumReplyLength + 1), request.Locale, Emotion.Happy))), Simulation());
        Assert.Equal(DialogOutcome.Fallback, (await service.ReplyAsync(Input(), TestContext.Current.CancellationToken)).Outcome);
    }

    [Fact]
    public async Task ASecondConcurrentTurnIsRejectedWithoutQueueing()
    {
        var token = TestContext.Current.CancellationToken;
        var entered = new TaskCompletionSource(TaskCreationOptions.RunContinuationsAsynchronously);
        var release = new TaskCompletionSource(TaskCreationOptions.RunContinuationsAsynchronously);
        var provider = new StubProvider(async (request, ct) =>
        {
            entered.SetResult();
            await release.Task.WaitAsync(ct);
            return new("Reply", request.Locale, Emotion.Neutral);
        });
        using var service = Service(provider, Simulation());
        var first = service.ReplyAsync(Input(), token);
        try
        {
            await entered.Task.WaitAsync(token);
            var second = await service.ReplyAsync(Input(), token);
            Assert.Equal(DialogOutcome.Busy, second.Outcome);
            Assert.Null(second.Text);
        }
        finally
        {
            release.TrySetResult();
            await first;
        }
        Assert.Equal(DialogOutcome.Completed, (await first).Outcome);
    }

    [Fact]
    public async Task CallerCancellationIsNotConvertedToFallback()
    {
        using var source = CancellationTokenSource.CreateLinkedTokenSource(TestContext.Current.CancellationToken);
        using var service = Service(new StubProvider((_, _) =>
        {
            source.Cancel();
            source.Token.ThrowIfCancellationRequested();
            throw new InvalidOperationException("Cancellation expected.");
        }), Simulation());
        await Assert.ThrowsAnyAsync<OperationCanceledException>(() => service.ReplyAsync(Input(), source.Token));
    }

    [Fact]
    public async Task IndependentClientsDoNotShareLanguageHistory()
    {
        using var service = Service(new FakeAiProvider(), Simulation());
        var token = TestContext.Current.CancellationToken;
        var first = await service.ReplyAsync(Input() with { Text = "OK", LastReliableLocale = "pl-PL" }, token);
        var second = await service.ReplyAsync(Input() with { Text = "OK" }, token);
        Assert.Equal("pl-PL", first.Language.Locale);
        Assert.Equal("uk-UA", second.Language.Locale);
    }

    [Fact]
    public async Task CurrentSimulatedMoodAndProfileArePassedToProvider()
    {
        var token = TestContext.Current.CancellationToken;
        var simulation = Simulation();
        Control(simulation, PetEventKind.LcdTap, token);
        var mood = simulation.GetState().Mood;
        var provider = new StubProvider((request, _) =>
        {
            Assert.Equal(mood, request.Mood);
            Assert.Equal(90, request.Personality.Humor);
            return Task.FromResult(new AiDialogReply("Hello", request.Locale, Emotion.Neutral));
        });
        using var service = Service(provider, simulation);
        Assert.Equal(DialogOutcome.Completed, (await service.ReplyAsync(Input(), token)).Outcome);
    }

    [Fact]
    public async Task ConfiguredDeadlineCancelsProviderAndUsesFallback()
    {
        var provider = new StubProvider(async (_, ct) =>
        {
            await Task.Delay(Timeout.InfiniteTimeSpan, ct);
            throw new InvalidOperationException("Unreachable.");
        });
        using var service = new DialogService(provider, new(), new(), Simulation(),
            new DialogDeadline(TimeSpan.FromMilliseconds(50)));
        var result = await service.ReplyAsync(Input(), TestContext.Current.CancellationToken);
        Assert.Equal(DialogOutcome.Fallback, result.Outcome);
        Assert.Equal(Emotion.Neutral, result.Emotion);
    }

    private sealed class StubProvider(Func<AiDialogRequest, CancellationToken, Task<AiDialogReply>> generate) : IAiProvider
    {
        public string Name => "stub";
        public Task<AiDialogReply> GenerateAsync(AiDialogRequest request, CancellationToken cancellationToken) =>
            generate(request, cancellationToken);
    }
}
