// SPDX-License-Identifier: GPL-2.0-or-later
#ifndef ASHAMANE_COA_ENTRY_COMMAND_H
#define ASHAMANE_COA_ENTRY_COMMAND_H

#include <array>
#include <cstdint>
#include <sstream>
#include <string>

namespace CoaEntry
{
struct Request
{
    bool create = false;
    std::uint32_t account = 0;
    std::string name;
    unsigned sex = 0;
    std::array<unsigned, 5> appearance = {};
};

inline bool Parse(std::string const& args, Request& out)
{
    std::istringstream input(args);
    std::string action, account;
    Request request;
    if (!(input >> action >> account >> request.name) || (action != "create" && action != "check"))
        return false;
    if (account != "auto")
    {
        std::istringstream number(account);
        if (account.find_first_not_of("0123456789") != std::string::npos ||
            !(number >> request.account) || !request.account)
            return false;
    }
    request.create = action == "create";
    if (request.create && (!(input >> request.sex) || request.sex > 1))
        return false;
    input >> std::ws;
    if (!input.eof() && request.create)
    {
        for (unsigned& option : request.appearance)
            if (!(input >> option) || option > 255)
                return false;
        input >> std::ws;
    }
    if (!input.eof())
        return false;
    out = request;
    return true;
}
}
#endif
