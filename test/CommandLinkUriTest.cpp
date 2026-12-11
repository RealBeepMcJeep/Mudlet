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
#include "GroupedTest.h"
#include "utils.h"

#include <QtTest/QtTest>

class CommandLinkUriTest : public QObject
{
    Q_OBJECT

private slots:
    void testOnlyMudletLinksAreCommandLinks()
    {
        QVERIFY(CommandLinkUri::isCommandLinkUri(qsl("mudlet://command?text=look")));
        QVERIFY(CommandLinkUri::isCommandLinkUri(qsl("MUDLET://command?text=look")));
        QVERIFY(!CommandLinkUri::isCommandLinkUri(qsl("telnet://example.com:23")));
        QVERIFY(!CommandLinkUri::isCommandLinkUri(qsl("mudlets://command?text=look")));
    }

    void testALinkFillsTheCommandLine()
    {
        const auto link = CommandLinkUri::parse(qsl("mudlet://command?text=mgo%20recall"), qsl("secret"));
        QVERIFY(link);
        QCOMPARE(link->command, qsl("mgo recall"));
        QVERIFY(link->profile.isEmpty());
        QVERIFY(!link->submit);
    }

    void testALinkCanNameItsProfile()
    {
        const auto link = CommandLinkUri::parse(qsl("mudlet://command?text=look&profile=Aardwolf%20MUD"), QString());
        QVERIFY(link);
        QCOMPARE(link->profile, qsl("Aardwolf MUD"));
    }

    void testFormEncodingIsUnderstood()
    {
        const auto link = CommandLinkUri::parse(qsl("mudlet://command?text=say+1%2B1+is+2"), QString());
        QVERIFY(link);
        QCOMPARE(link->command, qsl("say 1+1 is 2"));
    }

    void testTheCommandSeparatorIsKept()
    {
        const auto link = CommandLinkUri::parse(qsl("mudlet://command?text=look%3B%3Bscore"), QString());
        QVERIFY(link);
        QCOMPARE(link->command, qsl("look;;score"));
    }

    void testOnlyTheRightKeySubmits()
    {
        const QString uri = qsl("mudlet://command?text=look&autosubmitkey=%1");
        QVERIFY(CommandLinkUri::parse(uri.arg(qsl("secret")), qsl("secret"))->submit);
        QVERIFY(!CommandLinkUri::parse(uri.arg(qsl("guess")), qsl("secret"))->submit);
        QVERIFY(!CommandLinkUri::parse(uri.arg(qsl("Secret")), qsl("secret"))->submit);
        QVERIFY(!CommandLinkUri::parse(qsl("mudlet://command?text=look"), qsl("secret"))->submit);
    }

    void testNoKeySetNeverSubmits()
    {
        QVERIFY(!CommandLinkUri::parse(qsl("mudlet://command?text=look&autosubmitkey="), QString())->submit);
        QVERIFY(!CommandLinkUri::parse(qsl("mudlet://command?text=look"), QString())->submit);
    }

    void testHiddenTextIsRefused_data()
    {
        QTest::addColumn<QString>("uri");
        QTest::newRow("second line") << qsl("mudlet://command?text=look%0Aquit");
        QTest::newRow("carriage return") << qsl("mudlet://command?text=look%0Dquit");
        QTest::newRow("escape") << qsl("mudlet://command?text=look%1Bquit");
        QTest::newRow("NUL") << qsl("mudlet://command?text=look%00quit");
        QTest::newRow("right-to-left override") << qsl("mudlet://command?text=look%E2%80%AEtiuq");
        QTest::newRow("line separator") << qsl("mudlet://command?text=look%E2%80%A8quit");
    }
    void testHiddenTextIsRefused()
    {
        QFETCH(QString, uri);
        QVERIFY(!CommandLinkUri::parse(uri, qsl("secret")));
    }

    void testWhatIsNotACommandIsRefused_data()
    {
        QTest::addColumn<QString>("uri");
        QTest::newRow("no text") << qsl("mudlet://command");
        QTest::newRow("empty text") << qsl("mudlet://command?text=");
        QTest::newRow("another action") << qsl("mudlet://connect?text=look");
        QTest::newRow("another scheme") << qsl("telnet://command?text=look");
        QTest::newRow("too long") << qsl("mudlet://command?text=%1").arg(QString(CommandLinkUri::scmMaxCommandLength + 1, QLatin1Char('a')));
    }
    void testWhatIsNotACommandIsRefused()
    {
        QFETCH(QString, uri);
        QVERIFY(!CommandLinkUri::parse(uri, qsl("secret")));
    }

    void testTheLongestCommandIsAccepted()
    {
        const QString command(CommandLinkUri::scmMaxCommandLength, QLatin1Char('a'));
        const auto link = CommandLinkUri::parse(qsl("mudlet://command?text=%1").arg(command), QString());
        QVERIFY(link);
        QCOMPARE(link->command, command);
    }
};

MUDLET_GROUPED_TEST_GUILESS_MAIN(CommandLinkUriTest)
#include "CommandLinkUriTest.moc"
