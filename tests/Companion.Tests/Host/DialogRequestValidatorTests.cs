using System.Text.Json;
using Companion.Domain.Dialog;
using Companion.Host.Contracts;
using Xunit;

namespace Companion.Tests.Host;

public sealed class DialogRequestValidatorTests
{
    private static DialogRequest Valid() => new() { Version = 1, CorrelationId = Guid.NewGuid(), Text = " Hello " };

    [Fact]
    public void NormalizesValidRequest()
    {
        Assert.True(DialogRequestValidator.TryNormalize(Valid(), out var input, out var errors));
        Assert.Empty(errors);
        Assert.NotNull(input);
        Assert.Equal("Hello", input.Text);
        Assert.Equal(LanguageMode.Auto, input.Mode);
    }

    [Theory]
    [InlineData(null)]
    [InlineData("")]
    [InlineData("   ")]
    public void RejectsBlankText(string? text)
    {
        Assert.False(DialogRequestValidator.TryNormalize(Valid() with { Text = text }, out _, out var errors));
        Assert.Contains("text", errors.Keys);
    }

    [Fact]
    public void RejectsOversizedText()
    {
        Assert.False(DialogRequestValidator.TryNormalize(Valid() with { Text = new string('x', 601) }, out _, out var errors));
        Assert.Contains("text", errors.Keys);
    }

    [Fact]
    public void RejectsInvalidVersionIdAndLanguages()
    {
        var invalid = Valid() with { Version = 2, CorrelationId = Guid.Empty, Mode = (LanguageMode)999,
            TutorLocale = "fr-FR", LastReliableLocale = "xx" };
        Assert.False(DialogRequestValidator.TryNormalize(invalid, out _, out var errors));
        Assert.Equal(5, errors.Count);
    }

    [Theory]
    [InlineData("""{"mode":1}""")]
    [InlineData("""{"mode":"unknown"}""")]
    [InlineData("""{"text":"hello","text":"bye"}""")]
    [InlineData("""{"privateMemory":"secret"}""")]
    public void RejectsUntrustedJsonShape(string json)
    {
        var options = new JsonSerializerOptions(JsonSerializerDefaults.Web);
        SimulationJson.Configure(options);
        Assert.Throws<JsonException>(() => JsonSerializer.Deserialize<DialogRequest>(json, options));
    }
}
