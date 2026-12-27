using Companion.Domain.Dialog;
using Xunit;

namespace Companion.Tests.Domain;

public sealed class LanguageRouterTests
{
    private readonly LanguageRouter _router = new();

    [Theory]
    [InlineData("Привіт, як справи?", "uk-UA")]
    [InlineData("Cześć, jak się masz?", "pl-PL")]
    [InlineData("Hello, how are you?", "en-US")]
    [InlineData("Dzien dobry", "pl-PL")]
    [InlineData("Companion, tell me something funny", "en-US")]
    [InlineData("Companion tell me something funny", "en-US")]
    [InlineData("Explain why the build failed", "en-US")]
    [InlineData("Companion, powiedz mi coś zabawnego", "pl-PL")]
    [InlineData("Companion, розкажи щось веселе", "uk-UA")]
    public void DetectsDistinctLanguageMarkers(string text, string expected)
    {
        var result = _router.Select(text, LanguageMode.Auto, null, "en-US");
        Assert.Equal(expected, result.Locale);
        Assert.Equal(expected, result.LastReliableLocale);
        Assert.Equal(LanguageSource.Detected, result.Source);
    }

    [Theory]
    [InlineData("OK")]
    [InlineData("так")]
    [InlineData("hello")]
    [InlineData("Companion")]
    [InlineData("Cześć hello how are you")]
    [InlineData("123")]
    public void AmbiguousTextPreservesPreviousLanguage(string text)
    {
        var result = _router.Select(text, LanguageMode.Auto, null, "pl-PL");
        Assert.Equal(new LanguageSelection("pl-PL", LanguageSource.Previous, "pl-PL"), result);
    }

    [Theory]
    [InlineData(LanguageMode.Ukrainian, "uk-UA")]
    [InlineData(LanguageMode.Polish, "pl-PL")]
    [InlineData(LanguageMode.English, "en-US")]
    public void ExplicitModeOverridesTutorAndDetection(LanguageMode mode, string expected)
    {
        var result = _router.Select("Hello, how are you?", mode, "pl-PL", "uk-UA");
        Assert.Equal(new LanguageSelection(expected, LanguageSource.Explicit, "uk-UA"), result);
    }

    [Fact]
    public void TutorOverridesDetectionWithoutReplacingLastReliableLanguage()
    {
        var result = _router.Select("Cześć, jak się masz?", LanguageMode.Auto, "en-US", "uk-UA");
        Assert.Equal(new LanguageSelection("en-US", LanguageSource.Tutor, "uk-UA"), result);
    }

    [Fact]
    public void AmbiguousFirstTurnUsesProfileDefault()
    {
        var result = _router.Select("OK", LanguageMode.Auto, null, null, "pl-PL");
        Assert.Equal(new LanguageSelection("pl-PL", LanguageSource.Default, null), result);
    }

    [Fact]
    public void SessionCanSwitchAcrossAllThreeLanguages()
    {
        var uk = _router.Select("Привіт, як справи?", LanguageMode.Auto, null, null);
        var pl = _router.Select("Cześć, jak się masz?", LanguageMode.Auto, null, uk.LastReliableLocale);
        var en = _router.Select("Hello, how are you?", LanguageMode.Auto, null, pl.LastReliableLocale);
        Assert.Equal("uk-UA", uk.Locale);
        Assert.Equal("pl-PL", pl.Locale);
        Assert.Equal("en-US", en.Locale);
        Assert.Equal("en-US", _router.Select("OK", LanguageMode.Auto, null, en.LastReliableLocale).Locale);
    }

    [Fact]
    public void CommonRequestsOverridePreviousLanguageInAutoMode()
    {
        var result = _router.Select("Companion, tell me something funny", LanguageMode.Auto, null, "uk-UA");
        Assert.Equal(new LanguageSelection("en-US", LanguageSource.Detected, "en-US"), result);
    }

    [Fact]
    public void UnsupportedSettingsAreRejected()
    {
        Assert.Throws<ArgumentException>(() => _router.Select("OK", LanguageMode.Auto, "fr-FR", null));
    }

    [Fact]
    public void PersonalityValidationRejectsInvalidTraitsAndLocale()
    {
        Assert.True(new PersonalityProfile().IsValid());
        Assert.False(new PersonalityProfile { Humor = 101 }.IsValid());
        Assert.False(new PersonalityProfile { Care = -1 }.IsValid());
        Assert.False(new PersonalityProfile { DefaultLocale = "fr-FR" }.IsValid());
    }
}
