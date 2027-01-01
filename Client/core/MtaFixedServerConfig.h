#pragma once

#include <cstdint>

/*
 * Single-server client configuration.
 *
 * Change kServerIp and kServerPort here when the target server changes.
 * 127.0.0.1 is the IPv4 loopback address (localhost) for local testing.
 */
namespace MtaFixedServer
{
    inline constexpr char kServerIp[] = "127.0.0.1";
    inline constexpr uint16_t kServerPort = 22003;

    constexpr bool IsIPv4Literal(const char* text) noexcept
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

    constexpr bool IsConfigured() noexcept
    {
        if (!IsIPv4Literal(kServerIp) || kServerPort == 0)
            return false;

        return !(kServerIp[0] == '0' && kServerIp[1] == '.' &&
                 kServerIp[2] == '0' && kServerIp[3] == '.' &&
                 kServerIp[4] == '0' && kServerIp[5] == '.' &&
                 kServerIp[6] == '0' && kServerIp[7] == '\0');
    }

    constexpr bool IsAllowed(const char* host, uint16_t port) noexcept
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

    static_assert(IsConfigured(), "The fixed server endpoint must be a valid IPv4 address and port.");
    static_assert(IsAllowed(kServerIp, kServerPort), "The configured endpoint must be allowed.");
    static_assert(!IsAllowed("127.0.0.2", kServerPort), "Other IPv4 addresses must be rejected.");
    static_assert(!IsAllowed(kServerIp, static_cast<uint16_t>(kServerPort + 1)), "Other ports must be rejected.");
    static_assert(!IsAllowed("localhost", kServerPort), "Hostnames must be rejected.");
}
