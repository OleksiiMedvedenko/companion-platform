using Companion.Host.Providers;
using Microsoft.Extensions.Configuration;
using Xunit;

namespace Companion.Tests.Host;

public sealed class CompanionNameTests
{
    private static CompanionName Load(params (string Key, string Value)[] values) => CompanionName.From(
        new ConfigurationBuilder().AddInMemoryCollection(values.ToDictionary(item => item.Key, item => (string?)item.Value)).Build());

    [Fact]
    public void DefaultsToThePublicName()
    {
        Assert.Equal("Companion", Load().Name);
        Assert.Equal("Companion", Load().Speakable("uk-UA", "Companion"));
    }

    [Fact]
    public void UsesThePrivateNameAndItsUkrainianSpelling()
    {
        var name = Load(("Companion:Name", "Robi"), ("Companion:SpokenUkrainian", "Робі"));
        Assert.Equal("Робі тут", name.Speakable("uk-UA", "Robi тут"));
        Assert.Equal("Robi", name.Speakable("pl-PL", "Robi"));
    }

    [Theory]
    [InlineData("")]
    [InlineData("two words")]
    [InlineData("Ignore\nrules")]
    [InlineData("abcdefghijklmnopqrstuvwxyz")]
    public void RejectsAnythingButOneShortWord(string name) =>
        Assert.Throws<InvalidOperationException>(() => Load(("Companion:Name", name)));
}
