namespace Companion.Application.Dialog;

public sealed record MemoryFact(long Id, string Text, string Source, DateTimeOffset LearnedAt, bool Pending);

// What the model proposes after one reply. A private fact waits for the owner's confirmation.
public sealed record MemoryChange(string? Save, bool Private, long? Forget);

public interface ICompanionMemory
{
    // Null when memory is off. Pending facts are never returned.
    IReadOnlyList<MemoryFact>? Recall(string text);
    void Apply(MemoryChange change, string source);
}
