#include "MtaFixedServerConfig.h"

int main()
{
    if (!MtaFixedServer::IsIPv4Literal("1.2.3.4") ||
        !MtaFixedServer::IsIPv4Literal("255.255.255.255") ||
        MtaFixedServer::IsIPv4Literal("") ||
        MtaFixedServer::IsIPv4Literal("1.2.3") ||
        MtaFixedServer::IsIPv4Literal("1.2.3.256") ||
        MtaFixedServer::IsIPv4Literal("1.2.3.4.5") ||
        MtaFixedServer::IsIPv4Literal("host.example"))
        return 1;

    if (MtaFixedServer::IsAllowed(nullptr, MtaFixedServer::kServerPort))
        return 2;

    const uint16_t wrongPort =
        MtaFixedServer::kServerPort == 65535
            ? static_cast<uint16_t>(MtaFixedServer::kServerPort - 1)
            : static_cast<uint16_t>(MtaFixedServer::kServerPort + 1);
    if (MtaFixedServer::IsAllowed(MtaFixedServer::kServerIp, wrongPort))
        return 3;

    if (MtaFixedServer::IsConfigured())
    {
        if (!MtaFixedServer::IsAllowed(
                MtaFixedServer::kServerIp, MtaFixedServer::kServerPort))
            return 4;
        if (MtaFixedServer::IsAllowed("127.0.0.1", MtaFixedServer::kServerPort) &&
            MtaFixedServer::kServerIp[0] != '1')
            return 5;
    }
    else if (MtaFixedServer::IsAllowed(
                 MtaFixedServer::kServerIp, MtaFixedServer::kServerPort))
    {
        return 6;
    }

    return 0;
}
