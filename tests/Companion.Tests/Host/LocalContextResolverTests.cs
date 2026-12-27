using Companion.Host.Context;
using Xunit;

namespace Companion.Tests.Host;

public sealed class LocalContextResolverTests
{
    [Theory]
    [InlineData("що цікавого муні розкажеш", "муні", "мені", "що цікавого мені розкажеш")]
    [InlineData("знову все злому в", "злому в", "зламав", "знову все зламав")]
    [InlineData("помилка узбір ці", "узбір ці", "у збірці", "помилка у збірці")]
    [InlineData("помилка у збір ці", "збір ці", "збірці", "помилка у збірці")]
    [InlineData("tell me somethng", "somethng", "something", "tell me something")]
    public void AppliesBoundedUniqueEdits(string text, string source, string candidate, string expected)
    {
        Assert.Equal(expected, LocalContextResolver.ApplyEdits(text, [new(source, candidate)]));
    }

    [Theory]
    [InlineData("злому в", "злому в", "зламай")]
    [InlineData("злому в", "злому в", "злакав")]
    [InlineData("муні і муні", "муні", "мені")]
    [InlineData("покажи `muni`", "muni", "menu")]
    [InlineData("C:\\work\\muni", "muni", "menu")]
    [InlineData("Muni is a name", "Muni", "menu")]
    [InlineData("муні", "муні", "зовсімінше")]
    [InlineData("муні", "інше", "мені")]
    [InlineData("foo_bar", "foo", "boo")]
    public void RejectsUnsafeOrAmbiguousEdits(string text, string source, string candidate)
    {
        Assert.Equal(text, LocalContextResolver.ApplyEdits(text, [new(source, candidate)]));
    }

    [Theory]
    [InlineData("Ти знаєш що таке мундоракс?", "мундоракс")]
    [InlineData("Що означає планета?", "планета")]
    [InlineData("Co to jest nowasfera?", "nowasfera")]
    [InlineData("What does blarnix mean?", "blarnix")]
    [InlineData("Що таке Muni в нашому проєкті?", null)]
    [InlineData("What is MUNI_55?", null)]
    [InlineData("Придумай історію про мундоракс", null)]
    public void LooksUpOnlyIsolatedDefinitionQuestions(string text, string? term)
    {
        Assert.Equal(term, LocalContextResolver.DefinitionTerm(text));
    }

    [Fact]
    public void RejectsOverlappingOrExcessiveEditsAsAWhole()
    {
        const string text = "one two three";
        Assert.Equal(text, LocalContextResolver.ApplyEdits(text, [new("one", "on"), new("one two", "one too")]));
        Assert.Equal(text, LocalContextResolver.ApplyEdits(text, [new("one", "on"), new("two", "too"), new("three", "tree")]));
    }

    [Theory]
    [InlineData("не вимикай Companion", "не", "ми")]
    [InlineData("nie wyłączaj Companion", "nie", "niee")]
    [InlineData("do not restart Companion", "not", "now")]
    [InlineData("мені сумно", "сумно", "сумна")]
    [InlineData("I am sad", "sad", "bad")]
    [InlineData("Companion sprawdź чи ollama działa", "ollama", "ollam")]
    [InlineData("Що означає QZPM у моєму логу?", "логу", "рогу")]
    public void ProtectsCriticalMeaningAndTerms(string text, string source, string candidate)
    {
        Assert.Equal(text, LocalContextResolver.ApplyEdits(text, [new(source, candidate)]));
    }

    [Fact]
    public void ResolutionKeepsOriginalAndLabelsSuggestion()
    {
        var edits = new ContextEdit[] { new("муні", "мені") };
        var result = new ContextResolution("що цікавого муні розкажеш", "що цікавого мені розкажеш", Edits: edits);
        Assert.Equal("що цікавого муні розкажеш", result.OriginalText);
        Assert.Equal(NormalizationDecision.Suggested, result.Decision);
        Assert.Equal(NormalizationDecision.Unchanged, new ContextResolution(result.OriginalText).Decision);
        Assert.Equal(NormalizationDecision.Clarify,
            new ContextResolution(result.OriginalText, UnknownTerm: "муні").Decision);
    }
}
