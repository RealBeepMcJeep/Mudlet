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


#include "CommandLinkUri.h"

#include <QUrl>
#include <QUrlQuery>

#include "utils.h"

bool CommandLinkUri::isCommandLinkUri(const QString& uri)
{
    return uri.startsWith(qsl("mudlet:"), Qt::CaseInsensitive);
}

std::optional<CommandLink> CommandLinkUri::parse(const QString& uri, const QString& submitKey)
{
    const QUrl url(uri);
    if (!url.isValid() || url.scheme().compare(qsl("mudlet"), Qt::CaseInsensitive) != 0 || url.host() != qsl("command")) {
        return std::nullopt;
    }

    // A browser's form encoding writes a space as +, and a + as %2B
    const QUrlQuery query(url.query(QUrl::FullyEncoded).replace(QLatin1Char('+'), qsl("%20")));
    CommandLink link;
    link.command = query.queryItemValue(qsl("text"), QUrl::FullyDecoded);
    if (link.command.isEmpty() || link.command.size() > scmMaxCommandLength) {
        return std::nullopt;
    }
    for (const QChar character : std::as_const(link.command)) {
        switch (character.category()) {
        case QChar::Other_Control:
        case QChar::Other_Format:
        case QChar::Separator_Line:
        case QChar::Separator_Paragraph:
            return std::nullopt;
        default:
            break;
        }
    }

    link.profile = query.queryItemValue(qsl("profile"), QUrl::FullyDecoded);
    link.submit = !submitKey.isEmpty() && query.queryItemValue(qsl("autosubmitkey"), QUrl::FullyDecoded) == submitKey;
    return link;
}
