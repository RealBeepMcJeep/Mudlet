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


#include <QTemporaryDir>
#include <QtTest/QtTest>

#include "Host.h"
#include "HostManager.h"
#include "MudletApp.h"
#include "MudletInstanceCoordinator.h"
#include "PortableModeTestHelper.h"
#include "ProfileTestHelper.h"
#include "TCommandLine.h"
#include "TMainConsole.h"
#include "TelnetServerStub.h"
#include "mudlet.h"

#include "GroupedTest.h"

class CommandLinkTest : public QObject
{
    Q_OBJECT

private:
    QTemporaryDir mConfigDir;
    QByteArray mSavedXdg;
    TelnetServerStub* mpServer = nullptr;
    Host* mpBackgroundHost = nullptr;
    Host* mpFrontHost = nullptr;
    const QString mBackgroundHostname = qsl("CommandLink-Background");
    const QString mFrontHostname = qsl("CommandLink-Front");
    const QString mKey = qsl("trusted key");
    QString mPort;
    const QString mLocalhost = qsl("localhost");

private slots:
    void initTestCase()
    {
        if (portableMarkerPresent()) {
            QSKIP("portable.txt present - it takes precedence over XDG_CONFIG_HOME, so the config dir cannot be redirected");
        }

        QVERIFY(mConfigDir.isValid());
        QVERIFY(QDir().mkpath(qsl("%1/mudlet/profiles").arg(mConfigDir.path())));
        mSavedXdg = qgetenv("XDG_CONFIG_HOME");
        qputenv("XDG_CONFIG_HOME", mConfigDir.path().toUtf8());

        mpServer = new TelnetServerStub(qApp);
        mpServer->start(mLocalhost, 0);
        mPort = QString::number(mpServer->serverPort());
        mudlet::start();
        mudlet::self()->setupConfig();
        mudlet::self()->takeOwnershipOfInstanceCoordinator(std::make_unique<MudletInstanceCoordinator>("MudletInstanceCoordinator"));
        mudlet::self()->init();
        mudlet::self()->setStorePasswordsSecurely(false);

        startProfile(mBackgroundHostname);
        if (QTest::currentTestFailed()) {
            return;
        }
        mpBackgroundHost = HostManager::self()->getHost(mBackgroundHostname);
        QVERIFY(mpBackgroundHost);

        startProfile(mFrontHostname);
        if (QTest::currentTestFailed()) {
            return;
        }
        mpFrontHost = HostManager::self()->getHost(mFrontHostname);
        QVERIFY(mpFrontHost);
        QCOMPARE(mudlet::self()->getActiveHost(), mpFrontHost);

        MudletApp::getQSettings()->setValue(qsl("commandLinkSubmitKey"), mKey);
    }

    void cleanupTestCase()
    {
        delete mpServer;
        mpServer = nullptr;
        mpBackgroundHost = nullptr;
        mpFrontHost = nullptr;
        if (mudlet::self()) {
            MudletApp::getQSettings()->remove(qsl("commandLinkSubmitKey"));
            delete mudlet::self();
        }
        mSavedXdg.isNull() ? qunsetenv("XDG_CONFIG_HOME") : qputenv("XDG_CONFIG_HOME", mSavedXdg);
    }

    void init()
    {
        mudlet::self()->setActiveProfileTab(mFrontHostname);
        mpFrontHost->mainConsoleView()->mpCommandLine->clear();
        mpBackgroundHost->mainConsoleView()->mpCommandLine->clear();
    }

    void test_aLinkFillsTheActiveProfilesCommandLine()
    {
        mudlet::self()->handleCommandLink(qsl("mudlet://command?text=look%20around"));

        QCOMPARE(commandLineText(mpFrontHost), qsl("look around"));
        verifyNotSent(qsl("look around"));
    }

    void test_aLinkNamingAProfileBringsThatProfileForward()
    {
        mudlet::self()->handleCommandLink(qsl("mudlet://command?text=score&profile=%1").arg(mBackgroundHostname));

        QCOMPARE(commandLineText(mpBackgroundHost), qsl("score"));
        QVERIFY(commandLineText(mpFrontHost).isEmpty());
        QCOMPARE(mudlet::self()->getActiveHost(), mpBackgroundHost);
    }

    void test_aLinkWithTheKeySendsItsCommand()
    {
        const QString command = qsl("commandlinksent");
        mudlet::self()->handleCommandLink(qsl("mudlet://command?text=%1&autosubmitkey=trusted%20key").arg(command));

        QTRY_VERIFY_WITH_TIMEOUT(mpServer->receivedSoFar().contains(command.toUtf8()), 5000);
        QVERIFY2(commandLineText(mpFrontHost).isEmpty(), "a command sent by a link must not also be left on the command line");
    }

    void test_aLinkWithAnotherKeyOnlyFills()
    {
        const QString command = qsl("commandlinkguessed");
        mudlet::self()->handleCommandLink(qsl("mudlet://command?text=%1&autosubmitkey=guess").arg(command));

        QCOMPARE(commandLineText(mpFrontHost), command);
        verifyNotSent(command);
    }

    void test_aLinkToAProfileThatIsNotOpenChangesNothing()
    {
        mudlet::self()->handleCommandLink(qsl("mudlet://command?text=look&profile=NotOpen"));

        QVERIFY(commandLineText(mpFrontHost).isEmpty());
        QVERIFY(commandLineText(mpBackgroundHost).isEmpty());
        QCOMPARE(mudlet::self()->getActiveHost(), mpFrontHost);
    }

    void test_aLinkWithHiddenTextChangesNothing()
    {
        mudlet::self()->handleCommandLink(qsl("mudlet://command?text=look%0Aquit&autosubmitkey=trusted%20key"));

        QVERIFY(commandLineText(mpFrontHost).isEmpty());
        verifyNotSent(qsl("quit"));
    }

private:
    static QString commandLineText(Host* pHost) { return pHost->mainConsoleView()->mpCommandLine->toPlainText(); }

    void verifyNotSent(const QString& command)
    {
        // Sent commands reach the stub through the event loop, so give one the chance to arrive
        QTest::qWait(200);
        QVERIFY2(!mpServer->receivedSoFar().contains(command.toUtf8()), qPrintable(qsl("\"%1\" was sent to the game").arg(command)));
    }

    void startProfile(const QString& hostname)
    {
        auto host = TestProfile::create(hostname, mLocalhost, mPort);
        if (!host) {
            QFAIL("No active host available for the test.");
        }
        if (!TestProfile::waitForConnection(host)) {
            QFAIL("Could not connect with the host.");
        }
    }
};

#include "CommandLinkTest.moc"
MUDLET_GROUPED_TEST_MAIN(CommandLinkTest)
