// superpattern-mcp: the program AI apps start ("superpattern-mcp --mcp"). See McpBridge.h.
// juce_core only, no window and no audio engine, so it starts at once.

#include "McpBridge.h"
#include <iostream>

#if JUCE_WINDOWS
 #include <fcntl.h>
 #include <io.h>
#endif

int main (int argc, char* argv[])
{
    const juce::StringArray args (argv + 1, argc - 1);

    if (args.contains ("--version"))
    {
        std::cout << "superpattern-mcp " << SP_VERSION_STRING << std::endl;
        return 0;
    }

    if (! args.contains ("--mcp"))
    {
        std::cerr << "superpattern-mcp " << SP_VERSION_STRING << ": lets AI apps control SuperPattern (MCP over stdio).\n\n"
                     "Usage: superpattern-mcp --mcp\n\n"
                     "Add it to your AI app as an MCP server with the argument --mcp. It talks to the running\n"
                     "SuperPattern (app or plugin) on 127.0.0.1 and starts the app when none is running.\n"
                     "Environment: SUPERPATTERN_PORT (first port to try), SUPERPATTERN_INSTANCE (a plugin\n"
                     "instance, see GET /health), SUPERPATTERN_APP (the app to start).\n";
        return 2;
    }

   #if JUCE_WINDOWS
    // Plain "\n" line ends on the protocol stream.
    _setmode (_fileno (stdin), _O_BINARY);
    _setmode (_fileno (stdout), _O_BINARY);
   #endif

    sp::control::McpBridge bridge (&sp::control::McpBridge::startInstalledApp);
    return bridge.run (std::cin, std::cout, std::cerr);
}
