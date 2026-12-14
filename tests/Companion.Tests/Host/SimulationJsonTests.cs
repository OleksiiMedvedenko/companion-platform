using System.Text.Json;
using Companion.Host.Contracts;
using Xunit;

namespace Companion.Tests.Host;

public sealed class SimulationJsonTests
{
    [Theory]
    [InlineData("""{"v":1,"v":1}""")]
    [InlineData("""{"v":"1"}""")]
    [InlineData("""{"v":1,"unknown":true}""")]
    [InlineData("""{"V":1}""")]
    public void InvalidJsonEnvelopeIsRejected(string json)
    {
        var options = new JsonSerializerOptions(JsonSerializerDefaults.Web);
        SimulationJson.Configure(options);
        Assert.Throws<JsonException>(() => JsonSerializer.Deserialize<SimulationEventRequest>(json, options));
    }
}
