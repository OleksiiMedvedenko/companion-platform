using System.Globalization;
using System.Text.RegularExpressions;
using Companion.Application.Dialog;
using Microsoft.Data.Sqlite;

namespace Companion.Host.Context;

public sealed record MemorySnapshot(bool Enabled, IReadOnlyList<MemoryFact> Facts)
{
    public int V => 1;
}

// Facts about the owner in one SQLite file on this computer. Off until the owner turns it on.
public sealed class LocalMemory(TimeProvider time, ILogger<LocalMemory> logger, string? folder = null) : ICompanionMemory
{
    public const int MaximumFacts = 200;
    public const int MaximumRecalled = 30;
    public const int MaximumFactLength = 160;
    private const string Owner = "owner";
    private readonly Lock _gate = new();
    private readonly string _file = Path.Combine(folder ?? DefaultFolder(), "memory.db");
    private bool _ready;

    public IReadOnlyList<MemoryFact>? Recall(string text)
    {
        try
        {
            var snapshot = Read();
            if (!snapshot.Enabled) return null;
            var known = snapshot.Facts.Where(fact => !fact.Pending).ToArray();
            if (known.Length <= MaximumRecalled) return known;
            var stems = Stems(text);
            // The order by id keeps the prompt the same between turns, so the model does not read it again.
            return known.OrderByDescending(fact => Stems(fact.Text).Count(stems.Contains)).ThenByDescending(fact => fact.Id)
                .Take(MaximumRecalled).OrderBy(fact => fact.Id).ToArray();
        }
        catch (Exception error) when (IsStorage(error)) { Warn(error); return null; }
    }

    public void Apply(MemoryChange change, string source)
    {
        try
        {
            Use(connection =>
            {
                using var transaction = connection.BeginTransaction();
                if (!IsEnabled(connection)) return;
                if (change.Forget is { } old) Run(connection, "DELETE FROM fact WHERE id = $id AND profile = $profile", ("$id", old));
                if (change.Save?.Trim() is { Length: > 2 and <= MaximumFactLength } text && !text.Contains('\n')
                    && !List(connection).Any(fact => Words(text).IsSubsetOf(Words(fact.Text))))
                {
                    Run(connection, "INSERT INTO fact(profile, text, source, learned_utc, pending) VALUES($profile, $text, $source, $at, $pending)",
                        ("$text", text), ("$source", source.Length > 200 ? source[..200] : source),
                        ("$at", time.GetUtcNow().ToString("O", CultureInfo.InvariantCulture)), ("$pending", change.Private ? 1 : 0));
                    Run(connection, "DELETE FROM fact WHERE profile = $profile AND id NOT IN "
                        + "(SELECT id FROM fact WHERE profile = $profile ORDER BY id DESC LIMIT $limit)", ("$limit", MaximumFacts));
                }
                transaction.Commit();
            });
        }
        catch (Exception error) when (IsStorage(error)) { Warn(error); }
    }

    public MemorySnapshot Read()
    {
        MemorySnapshot result = new(false, []);
        Use(connection => result = new(IsEnabled(connection), List(connection)));
        return result;
    }

    public void SetEnabled(bool enabled) => Use(connection => Run(connection,
        "INSERT INTO setting(profile, name, value) VALUES($profile, 'enabled', $value) "
        + "ON CONFLICT(profile, name) DO UPDATE SET value = excluded.value", ("$value", enabled ? "1" : "0")));

    public void Confirm(long id) => Use(connection =>
        Run(connection, "UPDATE fact SET pending = 0 WHERE id = $id AND profile = $profile", ("$id", id)));

    public void Forget(long id) => Use(connection =>
        Run(connection, "DELETE FROM fact WHERE id = $id AND profile = $profile", ("$id", id)));

    public void ForgetAll() => Use(connection =>
    {
        Run(connection, "DELETE FROM fact WHERE profile = $profile");
        Run(connection, "VACUUM");
    });

    private static string DefaultFolder() => Environment.GetEnvironmentVariable("COMPANION_MEMORY_DATA") is { Length: > 0 } data
        ? data : Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData), "CompanionPlatform");

    private static bool IsStorage(Exception error) => error is SqliteException or IOException or UnauthorizedAccessException or FormatException;

    // Never the text of a fact.
    private void Warn(Exception error) => logger.LogWarning("Companion memory is not available: {Error}.", error.GetType().Name);

    // A fact with no new word is already known. "Не" and numbers count as words.
    private static HashSet<string> Words(string text) => Regex.Matches(text.ToLowerInvariant(), @"[\p{L}\d]+")
        .Select(match => match.Value).ToHashSet(StringComparer.Ordinal);

    private static HashSet<string> Stems(string text) => Regex.Matches(text.ToLowerInvariant(), @"\p{L}{4,}")
        .Select(match => match.Value[..Math.Min(5, match.Length)]).ToHashSet(StringComparer.Ordinal);

    private void Use(Action<SqliteConnection> action)
    {
        lock (_gate)
        {
            Directory.CreateDirectory(Path.GetDirectoryName(_file)!);
            using var connection = new SqliteConnection(new SqliteConnectionStringBuilder { DataSource = _file, Pooling = false }.ToString());
            connection.Open();
            // Deleted text is overwritten in the file.
            Run(connection, "PRAGMA secure_delete = ON");
            if (!_ready) { Migrate(connection); _ready = true; }
            action(connection);
        }
    }

    private static void Migrate(SqliteConnection connection)
    {
        using var version = connection.CreateCommand();
        version.CommandText = "PRAGMA user_version";
        var current = Convert.ToInt32(version.ExecuteScalar(), CultureInfo.InvariantCulture);
        if (current > 1) throw new IOException("The memory file is from a newer version.");
        if (current == 1) return;
        using var transaction = connection.BeginTransaction();
        Run(connection, """
            CREATE TABLE setting(profile TEXT NOT NULL, name TEXT NOT NULL, value TEXT NOT NULL, PRIMARY KEY(profile, name));
            CREATE TABLE fact(id INTEGER PRIMARY KEY AUTOINCREMENT, profile TEXT NOT NULL, text TEXT NOT NULL,
                source TEXT NOT NULL, learned_utc TEXT NOT NULL, pending INTEGER NOT NULL);
            PRAGMA user_version = 1;
            """);
        transaction.Commit();
    }

    private static bool IsEnabled(SqliteConnection connection)
    {
        using var command = connection.CreateCommand();
        command.CommandText = "SELECT value FROM setting WHERE profile = $profile AND name = 'enabled'";
        command.Parameters.AddWithValue("$profile", Owner);
        return command.ExecuteScalar() is "1";
    }

    private static List<MemoryFact> List(SqliteConnection connection)
    {
        using var command = connection.CreateCommand();
        command.CommandText = "SELECT id, text, source, learned_utc, pending FROM fact WHERE profile = $profile ORDER BY id";
        command.Parameters.AddWithValue("$profile", Owner);
        using var reader = command.ExecuteReader();
        var facts = new List<MemoryFact>();
        while (reader.Read())
            facts.Add(new(reader.GetInt64(0), reader.GetString(1), reader.GetString(2),
                DateTimeOffset.Parse(reader.GetString(3), CultureInfo.InvariantCulture), reader.GetInt64(4) != 0));
        return facts;
    }

    private static void Run(SqliteConnection connection, string sql, params (string Name, object Value)[] values)
    {
        using var command = connection.CreateCommand();
        command.CommandText = sql;
        if (sql.Contains("$profile", StringComparison.Ordinal)) command.Parameters.AddWithValue("$profile", Owner);
        foreach (var (name, value) in values) command.Parameters.AddWithValue(name, value);
        command.ExecuteNonQuery();
    }
}
