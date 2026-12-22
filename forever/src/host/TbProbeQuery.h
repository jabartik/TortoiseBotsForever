// `.tb probe`: the server's floor, liquid and navmesh path read for a point (and an optional second point) from a
// character parked on the map. See host/TbProbeQueryPure.h for the argument forms, the answer line, the refusal codes
// and the rate bucket; the handler reads the world and sends the one line.
#pragma once

#include "ChatCommand.h"

class ChatHandler;

namespace TortoiseBots
{
namespace probeq
{
bool HandleProbe(ChatHandler* handler, Trinity::ChatCommands::Tail args);   // `.tb probe <character> <x,y,z> [<x,y,z>]`
}
}
