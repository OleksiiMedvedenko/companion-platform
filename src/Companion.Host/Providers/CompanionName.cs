namespace Companion.Host.Providers;

// The name the robot uses for itself. A private one belongs in appsettings.Local.json, which Git ignores.
public sealed record CompanionName(string Name = CompanionName.Default, string? SpokenUkrainian = null)
{
    public const string Default = "Companion";

    public static CompanionName From(IConfiguration configuration)
    {
        var name = Read("Companion:Name");
        return name is null ? new() : new(name, Read("Companion:SpokenUkrainian"));

        string? Read(string key)
        {
            if (configuration[key] is not { } value) return null;
            return value.Length is > 0 and <= 24 && value.All(char.IsLetterOrDigit) ? value
                : throw new InvalidOperationException($"{key} must be one word of at most 24 letters or digits.");
        }
    }

    // A Ukrainian voice reads Latin letters badly.
    public string Speakable(string locale, string text) => locale == "uk-UA" && SpokenUkrainian is not null
        ? text.Replace(Name, SpokenUkrainian, StringComparison.OrdinalIgnoreCase) : text;
}
