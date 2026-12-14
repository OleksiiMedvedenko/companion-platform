namespace Companion.Domain.Dialog;

public sealed record PersonalityProfile
{
    public string DefaultLocale { get; init; } = DialogLocales.Ukrainian;
    public int Friendliness { get; init; } = 90;
    public int Care { get; init; } = 90;
    public int Humor { get; init; } = 90;
    public int Sarcasm { get; init; } = 65;
    public int Grumpiness { get; init; } = 35;
    public int SelfIrony { get; init; } = 85;
    public int Curiosity { get; init; } = 80;
    public int Initiative { get; init; } = 55;
    public int Talkativeness { get; init; } = 45;
    public int Playfulness { get; init; } = 85;

    public bool IsValid() => DialogLocales.IsSupported(DefaultLocale)
        && new[] { Friendliness, Care, Humor, Sarcasm, Grumpiness, SelfIrony, Curiosity,
            Initiative, Talkativeness, Playfulness }.All(value => value is >= 0 and <= 100);
}
