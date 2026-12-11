#ifndef MUDLET_COMMANDLINKURI_H
#define MUDLET_COMMANDLINKURI_H

/***************************************************************************
 *   Copyright (C) 2026 by Mudlet Makers                                   *
 *                                                                         *
 *   This program is free software; you can redistribute it and/or modify  *
 *   it under the terms of the GNU General Public License as published by  *
 *   the Free Software Foundation; either version 2 of the License, or     *
 *   (at your option) any later version.                                   *
 *                                                                         *
 *   This program is distributed in the hope that it will be useful,       *
 *   but WITHOUT ANY WARRANTY; without even the implied warranty of        *
 *   MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the         *
 *   GNU General Public License for more details.                          *
 *                                                                         *
 *   You should have received a copy of the GNU General Public License     *
 *   along with this program; if not, write to the                         *
 *   Free Software Foundation, Inc.,                                       *
 *   59 Temple Place - Suite 330, Boston, MA  02111-1307, USA.             *
 ***************************************************************************/

#include <QString>

#include <optional>

// What a mudlet://command?text=...&profile=...&autosubmitkey=... link asks for
struct CommandLink
{
    QString command;
    // Empty for the profile in the active tab
    QString profile;
    // Sent straight away rather than left on the command line for the player to send
    bool submit = false;
};

class CommandLinkUri
{
public:
    static bool isCommandLinkUri(const QString& uri);
    // Any app or web page can open such a link, so one only sends its command with the key the player set,
    // and never while that is empty. A command with more than one line, or a character that does not print,
    // gets no further than the check, as the player could not see all of it on the command line.
    static std::optional<CommandLink> parse(const QString& uri, const QString& submitKey);

    static constexpr qsizetype scmMaxCommandLength = 4096;
};

#endif // MUDLET_COMMANDLINKURI_H
