#include "LocalHttp.h"

namespace sp::control::net
{
juce::Array<int> candidatePorts()
{
    int first = firstPort;
    const auto fromEnv = juce::SystemStats::getEnvironmentVariable (portVariable, {}).trim();
    if (fromEnv.isNotEmpty() && fromEnv.containsOnly ("0123456789"))
        first = fromEnv.getIntValue();

    juce::Array<int> ports;
    for (int p = first; p < first + numPorts && p < 65536; ++p)
        ports.add (p);
    return ports;
}

Response request (int port, const juce::String& method, const juce::String& path,
                  const juce::String& body, const juce::String& extraHeaders, int connectMs, int answerMs)
{
    juce::StreamingSocket socket;
    if (! socket.connect ("127.0.0.1", port, connectMs))
        return {};

    const auto payload = body.toUTF8();
    const auto payloadBytes = (int) payload.sizeInBytes() - 1;
    juce::String head;
    head << method << " " << path << " HTTP/1.1\r\n"
         << "Host: 127.0.0.1:" << port << "\r\n"
         << "Content-Type: application/json\r\n"
         << "Accept: application/json, text/event-stream\r\n"
         << extraHeaders
         << "Content-Length: " << payloadBytes << "\r\n"
         << "Connection: close\r\n\r\n";
    const auto headBytes = head.toUTF8();
    if (socket.write (headBytes.getAddress(), (int) headBytes.sizeInBytes() - 1) < 0
        || (payloadBytes > 0 && socket.write (payload.getAddress(), payloadBytes) < 0))
        return {};

    // The server closes the connection after its answer.
    juce::MemoryOutputStream received;
    char buffer[16384];
    while (socket.waitUntilReady (true, answerMs) == 1)
    {
        const int n = socket.read (buffer, (int) sizeof (buffer), false);
        if (n <= 0)
            break;
        received.write (buffer, (size_t) n);
    }

    const auto text = received.toUTF8();
    const int split = text.indexOf ("\r\n\r\n");
    if (! text.startsWith ("HTTP/") || split < 0)
        return {};
    return { text.fromFirstOccurrenceOf (" ", false, false).getIntValue(), text.substring (split + 4) };
}
} // namespace sp::control::net
