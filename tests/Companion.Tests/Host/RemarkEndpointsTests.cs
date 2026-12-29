using Companion.Application.Dialog;
using Companion.Domain.Behavior;
using Companion.Domain.Dialog;
using Companion.Host.Endpoints;
using Xunit;

namespace Companion.Tests.Host;

public sealed class RemarkEndpointsTests
{
    private static readonly PersonalityProfile Profile = new() { DefaultLocale = "uk-UA" };

    [Theory]
    [InlineData("uk-UA", "annoyed", true)]
    [InlineData("pl-PL", "offended", true)]
    [InlineData("ru-RU", "annoyed", false)]
    [InlineData("uk-UA", "pleased", false)]
    [InlineData(null, "annoyed", false)]
    public void OnlyKnownLanguagesAndGrudgesAreAccepted(string? locale, string feeling, bool valid) =>
        Assert.Equal(valid, RemarkEndpoints.IsValid(new(locale, feeling, null)));

    [Fact]
    public void WhatWasSaidIsLimited()
    {
        Assert.True(RemarkEndpoints.IsValid(new("en-US", "annoyed", ["One."])));
        Assert.False(RemarkEndpoints.IsValid(new("en-US", "annoyed", [new string('a', 111)])));
        Assert.False(RemarkEndpoints.IsValid(new("en-US", "annoyed", [.. Enumerable.Repeat("a", 7)])));
    }

    [Theory]
    [InlineData("«Я не лампа.»", "Я не лампа.")]
    [InlineData("Уже було.", null)]
    [InlineData("two\nlines", null)]
    [InlineData("**bold** line", null)]
    [InlineData("Досить 🙂", null)]
    [InlineData("", null)]
    public void OnlyOneNewSpeakableLinePasses(string text, string? expected) =>
        Assert.Equal(expected, RemarkEndpoints.Accept(text, ["уже було."]));

    [Fact]
    public async Task TheModelGetsTheSceneAndAFailureGivesNothing()
    {
        var provider = new Provider();
        Assert.Equal("Черга закрита.", await RemarkEndpoints.WriteAsync(provider, Profile, new("uk-UA", "offended", ["Перша."]), TestContext.Current.CancellationToken));
        Assert.True(provider.Asked is { Locale: "uk-UA", AllowHumor: true, History: null } asked && asked.Text.Contains("Перша.") && asked.Text.Contains("Ukrainian"));
        provider.Fails = true;
        Assert.Null(await RemarkEndpoints.WriteAsync(provider, Profile, new("uk-UA", "annoyed", null), TestContext.Current.CancellationToken));
    }

    private sealed class Provider : IAiProvider
    {
        public string Name => "test";
        public bool Fails { get; set; }
        public AiDialogRequest? Asked { get; private set; }
        public Task<AiDialogReply> GenerateAsync(AiDialogRequest request, CancellationToken cancellationToken)
        {
            Asked = request;
            return Fails ? throw new AiProviderException("off") : Task.FromResult(new AiDialogReply("Черга закрита.", request.Locale, Emotion.Neutral));
        }
    }
}
