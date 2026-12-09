#pragma once

#include <network_common.hpp>

#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

struct Ticket
{
    std::string applicantName;
    std::string description;
    int32_t priority = 1;
    double resolutionHours = 0.0;

    std::vector<char> serialize() const
    {
        std::vector<char> buffer;

        auto appendBytes = [&](const void* data, size_t size)
        {
            const auto* bytes = static_cast<const char*>(data);
            buffer.insert(buffer.end(), bytes, bytes + size);
        };

        auto appendString = [&](const std::string& str)
        {
            uint32_t len = static_cast<uint32_t>(str.size());
            appendBytes(&len, sizeof(len));
            if (len > 0)
            {
                appendBytes(str.data(), len);
            }
        };

        appendString(applicantName);
        appendString(description);
        appendBytes(&priority, sizeof(priority));
        appendBytes(&resolutionHours, sizeof(resolutionHours));

        return buffer;
    }

    static bool deserialize(const std::vector<char>& buffer, Ticket& out)
    {
        size_t offset = 0;

        auto readBytes = [&](void* dst, size_t size) -> bool
        {
            if (offset + size > buffer.size())
            {
                return false;
            }
            std::memcpy(dst, buffer.data() + offset, size);
            offset += size;
            return true;
        };

        auto readString = [&](std::string& str) -> bool
        {
            uint32_t len = 0;
            if (!readBytes(&len, sizeof(len)) || offset + len > buffer.size())
            {
                return false;
            }
            str.assign(buffer.data() + offset, len);
            offset += len;
            return true;
        };

        return readString(out.applicantName)
            && readString(out.description)
            && readBytes(&out.priority, sizeof(out.priority))
            && readBytes(&out.resolutionHours, sizeof(out.resolutionHours));
    }
};

inline bool sendAll(socket_t sock, const char* data, size_t totalSize)
{
    size_t sent = 0;
    while (sent < totalSize)
    {
        ssize_t n = send(sock, data + sent, static_cast<netsize_t>(totalSize - sent), 0);
        if (n <= 0)
        {
            return false;
        }
        sent += static_cast<size_t>(n);
    }
    return true;
}

inline bool recvAll(socket_t sock, char* data, size_t totalSize)
{
    size_t received = 0;
    while (received < totalSize)
    {
        ssize_t n = recv(sock, data + received, static_cast<netsize_t>(totalSize - received), 0);
        if (n <= 0)
        {
            return false;
        }
        received += static_cast<size_t>(n);
    }
    return true;
}
