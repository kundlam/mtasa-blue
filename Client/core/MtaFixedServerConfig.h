#pragma once

#include <cstdint>

/*
 * Single-server client configuration.
 *
 * Replace kServerIp with the server's literal IPv4 address. Keep the port in
 * this one place as well. 0.0.0.0 is an intentional unconfigured sentinel:
 * the client refuses every connection until a real server address is set.
 */
namespace MtaFixedServer
{
    inline constexpr char kServerIp[] = "0.0.0.0";
    inline constexpr uint16_t kServerPort = 22003;

    inline bool IsIPv4Literal(const char* text) noexcept
    {
        if (!text || !*text)
            return false;

        unsigned int octet = 0;
        unsigned int digits = 0;
        unsigned int octets = 0;

        for (const char* p = text;; ++p)
        {
            const char ch = *p;
            if (ch >= '0' && ch <= '9')
            {
                if ((digits == 1 && octet == 0) || ++digits > 3)
                    return false;
                octet = octet * 10 + static_cast<unsigned int>(ch - '0');
                if (octet > 255)
                    return false;
                continue;
            }

            if (ch == '.' || ch == '\0')
            {
                if (digits == 0)
                    return false;
                ++octets;
                if (ch == '\0')
                    return octets == 4;
                if (octets >= 4)
                    return false;
                octet = 0;
                digits = 0;
                continue;
            }
            return false;
        }
    }

    inline bool IsConfigured() noexcept
    {
        const bool isUnconfiguredSentinel =
            kServerIp[0] == '0' && kServerIp[1] == '.' &&
            kServerIp[2] == '0' && kServerIp[3] == '.' &&
            kServerIp[4] == '0' && kServerIp[5] == '.' &&
            kServerIp[6] == '0' && kServerIp[7] == '\0';
        return IsIPv4Literal(kServerIp) && !isUnconfiguredSentinel && kServerPort != 0;
    }

    inline bool IsAllowed(const char* host, uint16_t port) noexcept
    {
        if (!IsConfigured() || !host || port != kServerPort)
            return false;

        const char* expected = kServerIp;
        while (*expected && *host && *expected == *host)
        {
            ++expected;
            ++host;
        }
        return *expected == '\0' && *host == '\0';
    }
}
