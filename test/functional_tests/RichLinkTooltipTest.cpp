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

/*
 * A link's tooltip is shown as Qt rich text only when a script made the link
 * and opted in with TLinkStore::scmRichTooltipMarker. A game chooses the
 * tooltips of its MXP and OSC 8 links, so those stay text whatever they say.
 */

#include <QMouseEvent>
#include <QTemporaryDir>
#include <QToolTip>
#include <QtTest/QtTest>

#include "Host.h"
#include "HostManager.h"
#include "MudletApp.h"
#include "MudletInstanceCoordinator.h"
#include "PortableModeTestHelper.h"
#include "ProfileTestHelper.h"
#include "TBuffer.h"
#include "TConsoleModel.h"
#include "TMainConsole.h"
#include "TMxpProcessor.h"
#include "TTextEdit.h"
#include "TelnetServerStub.h"
#include "mudlet.h"

#include "GroupedTest.h"

using namespace std::chrono_literals;

class RichLinkTooltipTest : public QObject
{
    Q_OBJECT

private:
    QTemporaryDir mConfigDir;
    QByteArray mSavedXdg;
    TelnetServerStub* mpServer = nullptr;
    Host* mpHost = nullptr;
    const QString mHostname = qsl("RichLinkTooltip");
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
        mudlet::start();
        mudlet::self()->setupConfig();
        mudlet::self()->takeOwnershipOfInstanceCoordinator(std::make_unique<MudletInstanceCoordinator>("MudletInstanceCoordinator"));
        mudlet::self()->init();
        mudlet::self()->setStorePasswordsSecurely(false);

        deleteProfileDirectory(mHostname);

        auto host = TestProfile::create(mHostname, mLocalhost, QString::number(mpServer->serverPort()));
        QVERIFY2(host, "no active host available for the test");
        QVERIFY2(TestProfile::waitForConnection(host), "could not connect with the host");

        mpHost = HostManager::self()->getHost(mHostname);
        QVERIFY(mpHost);
    }

    void cleanupTestCase()
    {
        delete mpServer;
        mpServer = nullptr;
        mpHost = nullptr;
        if (mudlet::self()) {
            deleteProfileDirectory(mHostname);
            delete mudlet::self();
        }
        mSavedXdg.isNull() ? qunsetenv("XDG_CONFIG_HOME") : qputenv("XDG_CONFIG_HOME", mSavedXdg);
    }

    void test_aScriptsMarkedTooltipIsRich()
    {
        runLua(qsl("echoLink('RICHLINK', '', [[<!--rich--><span style='color:#ff66aa'><b>Rich</b></span>]], true)\necho('\\n')"));

        const int id = linkIdOf(qsl("RICHLINK"));
        QVERIFY2(id > 0, "echoLink() put no link in the main console, so this test covers nothing");
        const TLinkStore& store = mpHost->mainConsoleModel().buffer.mLinkStore;
        QVERIFY(store.fromScript(id));
        QVERIFY(store.richTooltip(id));
        QCOMPARE(store.tooltipText(id), qsl("Rich"));
        QCOMPARE(mpHost->mainConsoleModel().buffer.getLinkTooltip(id), qsl("Rich"));
        QCOMPARE(hoverTooltip(qsl("RICHLINK")), qsl("<qt><span style='color:#ff66aa'><b>Rich</b></span></qt>"));
    }

    void test_aScriptsUnmarkedTooltipStaysText()
    {
        runLua(qsl("echoLink('PLAINLINK', '', [[<b>Plain</b>]], true)\necho('\\n')"));

        const int id = linkIdOf(qsl("PLAINLINK"));
        QVERIFY2(id > 0, "echoLink() put no link in the main console, so this test covers nothing");
        const TLinkStore& store = mpHost->mainConsoleModel().buffer.mLinkStore;
        QVERIFY(store.fromScript(id));
        QVERIFY(!store.richTooltip(id));
        QCOMPARE(store.tooltipText(id), qsl("<b>Plain</b>"));
        QCOMPARE(hoverTooltip(qsl("PLAINLINK")), qsl("<html><body style='white-space:pre'>&lt;b&gt;Plain&lt;/b&gt;</body></html>"));
    }

    void test_aScriptsBlankRichTooltipShowsNothing()
    {
        runLua(qsl("echoLink('BLANKLINK', '', [[<!--rich-->  ]], true)\necho('\\n')"));

        QVERIFY2(linkIdOf(qsl("BLANKLINK")) > 0, "echoLink() put no link in the main console, so this test covers nothing");
        QCOMPARE(hoverTooltip(qsl("BLANKLINK")), QString());
    }

    void test_aPopupsTooltipIsRichOnlyWhenItIsNotAlsoAMenuLabel()
    {
        runLua(qsl("echoPopup('TIPPOPUP', {'', ''}, {[[<!--rich--><b>Tip</b>]], 'Look', 'Score'})\n"
                   "echoPopup('LABELPOPUP', {'', ''}, {[[<!--rich--><b>Look</b>]], 'Score'})\necho('\\n')"));

        const int tipId = linkIdOf(qsl("TIPPOPUP"));
        const int labelId = linkIdOf(qsl("LABELPOPUP"));
        QVERIFY2(tipId > 0 && labelId > 0, "echoPopup() put no link in the main console, so this test covers nothing");
        const TLinkStore& store = mpHost->mainConsoleModel().buffer.mLinkStore;
        QVERIFY(store.richTooltip(tipId));
        QCOMPARE(hoverTooltip(qsl("TIPPOPUP")), qsl("<qt><b>Tip</b></qt>"));
        QVERIFY(!store.richTooltip(labelId));
        QVERIFY(hoverTooltip(qsl("LABELPOPUP")).startsWith(qsl("<html><body style='white-space:pre'>&lt;!--rich--&gt;")));
    }

    void test_aScriptsSetLinkIsRich()
    {
        runLua(qsl("echo('SETLINK')\nmoveCursorEnd()\nselectString('SETLINK', 1)\nsetLink('', [[<!--rich--><i>Set</i>]])\ndeselect()\necho('\\n')"));

        const int id = linkIdOf(qsl("SETLINK"));
        QVERIFY2(id > 0, "setLink() put no link on the selection, so this test covers nothing");
        QVERIFY(mpHost->mainConsoleModel().buffer.mLinkStore.richTooltip(id));
    }

    // A game gives an OSC 8 link its tooltip in the JSON config
    void test_aGamesOsc8TooltipStaysText()
    {
        runLua(qsl(R"(feedTriggers('\27]8;;send:look?config={"tooltip":"<!--rich--><b>Game</b>"}\27\\GAMELINK\27]8;;\27\\\n'))"));

        const int id = linkIdOf(qsl("GAMELINK"));
        QVERIFY2(id > 0, "feedTriggers() made no OSC 8 link, so this test covers nothing");
        const TLinkStore& store = mpHost->mainConsoleModel().buffer.mLinkStore;
        QVERIFY2(store.tooltip(id).startsWith(TLinkStore::scmRichTooltipMarker),
                 qPrintable(qsl("the game's tooltip reached the store as \"%1\", without the marker, so this test covers nothing").arg(store.tooltip(id))));
        QVERIFY(!store.fromScript(id));
        QVERIFY(!store.richTooltip(id));
        QCOMPARE(store.tooltipText(id), store.tooltip(id));
        QVERIFY(hoverTooltip(qsl("GAMELINK")).startsWith(qsl("<html><body style='white-space:pre'>&lt;!--rich--&gt;")));
    }

    void test_aGamesMxpTooltipStaysText()
    {
        mpHost->setForceMXPProcessorOn(true);
        mpHost->mMxpProcessor.enable();
        mpHost->mMxpProcessor.setMode(MXP_MODE_CODE_LOCK_SECURE);
        std::string data{"<SEND href=\"look\" hint=\"&lt;!--rich--&gt;&lt;b&gt;Mxp&lt;/b&gt;\">MXPLINK</SEND>\n"};
        mpHost->printOnDisplay(data, true);
        mpHost->setForceMXPProcessorOn(false);

        const int id = linkIdOf(qsl("MXPLINK"));
        QVERIFY2(id > 0, "the <SEND> made no link, so this test covers nothing");
        const TLinkStore& store = mpHost->mainConsoleModel().buffer.mLinkStore;
        QVERIFY2(store.tooltip(id).startsWith(TLinkStore::scmRichTooltipMarker),
                 qPrintable(qsl("the game's tooltip reached the store as \"%1\", without the marker, so this test covers nothing").arg(store.tooltip(id))));
        QVERIFY(!store.richTooltip(id));
        QVERIFY(hoverTooltip(qsl("MXPLINK")).startsWith(qsl("<html><body style='white-space:pre'>&lt;!--rich--&gt;")));
    }

    // An MXP tag still open when its link's id comes round again finds a script's link there
    void test_aGameCannotRewriteAScriptsLink()
    {
        TBuffer& buffer = mpHost->mainConsoleModel().buffer;
        const int id = buffer.addLinkToStore(QStringList{qsl("look")}, QStringList{qsl("<!--rich-->&text;")}, QVector<int>(), QString(), -1, true);
        QStringList* links = nullptr;
        QStringList* hints = nullptr;
        mpHost->mMxpClient.getLink(id, &links, &hints);
        QVERIFY(!links && !hints);
    }

    void test_aCopiedLinkKeepsWhoMadeIt()
    {
        TBuffer source(mpHost);
        const int scriptId = source.mLinkStore.addLinks(QStringList{qsl("look")}, QStringList{qsl("<!--rich--><b>s</b>")}, mpHost, QVector<int>(), QString(), true);
        const int gameId = source.mLinkStore.addLinks(QStringList{qsl("look")}, QStringList{qsl("<!--rich--><b>g</b>")}, mpHost);

        TBuffer destination(mpHost);
        std::vector<TChar> formatting(2, TChar(Qt::white, Qt::black, TChar::None, scriptId));
        formatting[1] = TChar(Qt::white, Qt::black, TChar::None, gameId);
        destination.appendFormatted(qsl("SG"), formatting, source.mLinkStore);

        QList<int> ids;
        for (const auto& line : destination.buffer) {
            for (const TChar& character : line) {
                ids.append(character.linkIndex());
            }
        }
        QCOMPARE(ids.size(), 2);
        QVERIFY2(ids.at(0) > 0 && ids.at(1) > 0, "the copied characters carry no link index, so this test covers nothing");
        QVERIFY(destination.mLinkStore.richTooltip(ids.at(0)));
        QVERIFY(!destination.mLinkStore.richTooltip(ids.at(1)));
    }

private:
    void runLua(const QString& script) const
    {
        mpHost->getLuaInterpreter()->compileAndExecuteScript(script);
        qApp->processEvents();
    }

    // Column and line of the last place the main console shows text
    QPoint positionOf(const QString& text) const
    {
        const TBuffer& buffer = mpHost->mainConsoleModel().buffer;
        for (int y = static_cast<int>(buffer.lineBuffer.size()) - 1; y >= 0; --y) {
            const int column = static_cast<int>(buffer.lineBuffer.at(y).indexOf(text));
            if (column >= 0 && y < static_cast<int>(buffer.buffer.size()) && column < static_cast<int>(buffer.buffer.at(y).size())) {
                return QPoint(column, y);
            }
        }
        return QPoint(-1, -1);
    }

    int linkIdOf(const QString& text) const
    {
        const QPoint at = positionOf(text);
        return at.y() < 0 ? 0 : mpHost->mainConsoleModel().buffer.buffer.at(at.y()).at(at.x()).linkIndex();
    }

    static bool tooltipHidden() { return !QToolTip::isVisible(); }

    // What the main console hands QToolTip when the pointer rests on the text
    QString hoverTooltip(const QString& text) const
    {
        const QPoint at = positionOf(text);
        if (at.y() < 0) {
            return qsl("(text not found)");
        }
        // QToolTip keeps the last label, text and all, for a moment after it is told to hide
        QToolTip::hideText();
        QTest::qWaitFor(&tooltipHidden, 2s);
        TTextEdit* pPane = mpHost->mainConsoleView()->mUpperPane;
        const QPointF local(1, 1);
        const QMouseEvent event(QEvent::MouseMove, local, pPane->mapToGlobal(local.toPoint()), Qt::NoButton, Qt::NoButton, Qt::NoModifier);
        pPane->updateTextCursor(&event, at.y(), at.x(), false);
        // A tooltip that fades in is not visible straight away; one that never shows makes this wait out
        QTest::qWaitFor(&QToolTip::isVisible, 500ms);
        return QToolTip::isVisible() ? QToolTip::text() : QString();
    }

    void deleteProfileDirectory(const QString& profileName)
    {
        QDir dir(MudletApp::getMudletPath(enums::profileHomePath, profileName));
        if (dir.exists()) {
            dir.removeRecursively();
        }
    }
};

#include "RichLinkTooltipTest.moc"
MUDLET_GROUPED_TEST_MAIN(RichLinkTooltipTest)
