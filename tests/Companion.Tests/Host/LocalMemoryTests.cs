using Companion.Application.Dialog;
using Companion.Host.Context;
using Microsoft.Extensions.Logging.Abstractions;
using Xunit;

namespace Companion.Tests.Host;

public sealed class LocalMemoryTests : IDisposable
{
    private readonly string _folder = Path.Combine(Path.GetTempPath(), "companion-memory-" + Guid.NewGuid().ToString("N"));

    private LocalMemory Open() => new(TimeProvider.System, NullLogger<LocalMemory>.Instance, _folder);

    public void Dispose() { if (Directory.Exists(_folder)) Directory.Delete(_folder, true); }

    [Fact]
    public void NothingIsSavedUntilTheOwnerTurnsItOn()
    {
        var memory = Open();
        memory.Apply(new("Має кота.", false, null), "У мене є кіт.");
        Assert.Null(memory.Recall("кіт"));
        Assert.Empty(memory.Read().Facts);
        memory.SetEnabled(true);
        Assert.Empty(memory.Recall("кіт")!);
    }

    [Fact]
    public void FactsSurviveARestartWithTheirSource()
    {
        Open().SetEnabled(true);
        Open().Apply(new("Має кота Бублика.", false, null), "Мого кота звати Бублик.");
        Open().Apply(new("має кота бублика.", false, null), "Ще раз.");
        Open().Apply(new("Має Бублика.", false, null), "Ще раз.");
        var fact = Assert.Single(Open().Recall("Як звати кота?")!);
        Assert.Equal("Має кота Бублика.", fact.Text);
        Assert.Equal("Мого кота звати Бублик.", fact.Source);
    }

    [Fact]
    public void PrivateFactWaitsForConfirmation()
    {
        var memory = Open();
        memory.SetEnabled(true);
        memory.Apply(new("Має діабет.", true, null), "У мене діабет.");
        Assert.Empty(memory.Recall("здоров'я")!);
        memory.Confirm(Assert.Single(memory.Read().Facts).Id);
        Assert.Single(memory.Recall("здоров'я")!);
    }

    [Fact]
    public void ForgottenTextIsGoneFromTheFile()
    {
        var memory = Open();
        memory.SetEnabled(true);
        memory.Apply(new("UNIQUEFACT", false, null), "UNIQUESOURCE");
        memory.Apply(new("Новий факт.", false, memory.Read().Facts[0].Id), "x");
        Assert.Equal("Новий факт.", Assert.Single(memory.Read().Facts).Text);
        memory.ForgetAll();
        Assert.Empty(memory.Read().Facts);
        Assert.True(memory.Read().Enabled);
        foreach (var file in Directory.GetFiles(_folder))
            Assert.DoesNotContain("UNIQUE", System.Text.Encoding.UTF8.GetString(File.ReadAllBytes(file)));
    }

    [Fact]
    public void ManyFactsAreBoundedAndTheFittingOneIsFound()
    {
        var memory = Open();
        memory.SetEnabled(true);
        memory.Apply(new("Його сестра живе в Кракові.", false, null), "x");
        for (var i = 0; i < 60; i++) memory.Apply(new($"Факт номер {i}.", false, null), "x");
        var recalled = memory.Recall("Де живе моя сестра?")!;
        Assert.Equal(LocalMemory.MaximumRecalled, recalled.Count);
        Assert.Contains(recalled, fact => fact.Text.Contains("сестра", StringComparison.Ordinal));
    }

    [Fact]
    public void BrokenFileTurnsMemoryOffWithoutAnError()
    {
        Directory.CreateDirectory(_folder);
        File.WriteAllText(Path.Combine(_folder, "memory.db"), new string('x', 5000));
        var memory = Open();
        Assert.Null(memory.Recall("x"));
        memory.Apply(new("Має кота.", false, null), "x");
    }
}
