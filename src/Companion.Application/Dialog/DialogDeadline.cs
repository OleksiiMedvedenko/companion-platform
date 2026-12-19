namespace Companion.Application.Dialog;

public sealed class DialogDeadline
{
    public static DialogDeadline Default { get; } = new(TimeSpan.FromSeconds(5));
    public TimeSpan ProviderTimeout { get; }

    public DialogDeadline(TimeSpan providerTimeout)
    {
        if (providerTimeout <= TimeSpan.Zero || providerTimeout > TimeSpan.FromSeconds(30))
        {
            throw new ArgumentOutOfRangeException(nameof(providerTimeout));
        }
        ProviderTimeout = providerTimeout;
    }
}
