#include "MtaFixedServerConfig.h"

int main()
{
    if (!MtaFixedServer::IsIPv4Literal("1.2.3.4") ||
        !MtaFixedServer::IsIPv4Literal("255.255.255.255") ||
        MtaFixedServer::IsIPv4Literal("") ||
        MtaFixedServer::IsIPv4Literal("1.2.3") ||
        MtaFixedServer::IsIPv4Literal("1.2.3.256") ||
        MtaFixedServer::IsIPv4Literal("1.2.3.4.5") ||
        MtaFixedServer::IsIPv4Literal("01.2.3.4") ||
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

        const auto equals = [](const char* left, const char* right)
        {
            while (*left && *right && *left == *right)
            {
                ++left;
                ++right;
            }
            return *left == *right;
        };
        const char* otherHost = equals(MtaFixedServer::kServerIp, "255.255.255.254")
                                    ? "255.255.255.253"
                                    : "255.255.255.254";
        if (MtaFixedServer::IsAllowed(otherHost, MtaFixedServer::kServerPort) ||
            MtaFixedServer::IsAllowed("server.example.com", MtaFixedServer::kServerPort))
            return 5;
    }
    else if (MtaFixedServer::IsAllowed(
                 MtaFixedServer::kServerIp, MtaFixedServer::kServerPort))
    {
        return 6;
    }

    return 0;
}
