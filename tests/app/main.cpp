// Plays the app from an empty data folder to a finished game, as a person
// would, and checks what they would see. Screenshots go to $SHOTS if set.
#include <cmath>
#include <iostream>
#include <thread>

#include <dlfcn.h>

#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QGuiApplication>
#include <QJSValue>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QQmlContext>
#include <QQmlEngine>
#include <QQuickItem>
#include <QQuickView>
#include <QTimer>

#include "logos_sdk.h"
#include "lost_on_logos_backend.h"

static int failures = 0;
static void check(bool ok, const char *what) {
  std::cout << (ok ? "  ok    " : "  FAIL  ") << what << std::endl;
  failures += !ok;
}
static QJsonObject parse(const QString &s) { return QJsonDocument::fromJson(s.toUtf8()).object(); }

// ── osm: the real library, except the registry reads, which need a live
//    sequencer: those answer from $REGISTRY_JSON {region: {cid, checksum, version}}
static QJsonObject registry;
static bool registryDown = false;
static QStringList calls;
static QString storage; // "" real, or "down"
void Osm::invokeOpJsonAsync(const QString &name, const QString &args, std::function<void(QString)> done) {
  calls << name;
  const QJsonObject a = parse(args);
  auto answer = [done](const QJsonObject &o) {
    const QString s = QString::fromUtf8(QJsonDocument(o).toJson(QJsonDocument::Compact));
    QTimer::singleShot(5, qApp, [done, s] { done(s); });
  };
  if (qEnvironmentVariableIsEmpty("LIVE_REGION") && (name == "lookup_bulk" || name == "lookup")) {
    if (registryDown) return answer({{"ok", false}, {"error", "sequencer unreachable"}});
    if (name == "lookup") {
      const QJsonObject r = registry.value(a.value("region").toString()).toObject();
      if (r.isEmpty()) return answer({{"ok", false}, {"error", a.value("region").toString() + " is not registered on chain"}});
      return answer({{"ok", true}, {"result", QJsonObject{{"latest", r}}}});
    }
    QJsonObject st;
    for (const QString &p : a.value("regions").toString().split(',')) {
      const QJsonObject r = registry.value(p).toObject();
      st.insert(p, QJsonObject{{"registered", !r.isEmpty()}, {"latest", r.isEmpty() ? QJsonValue() : QJsonValue(QString::number(r.value("version").toInt()))}});
    }
    return answer({{"ok", true}, {"result", QJsonObject{{"statuses", st}, {"error_count", 0}}}});
  }
  if (name == "storage_status" && storage == "down") return answer({{"ok", true}, {"result", QJsonObject{{"source", "public"}, {"local_reachable", false}, {"public_reachable", false}}}});
  using Invoke = char *(*)(const char *, const char *);
  using Free = void (*)(char *);
  static void *lib = dlopen(qgetenv("OSM_LIB").constData(), RTLD_NOW);
  static auto invoke = reinterpret_cast<Invoke>(lib ? dlsym(lib, "logos_osm_invoke") : nullptr);
  static auto release = reinterpret_cast<Free>(lib ? dlsym(lib, "logos_osm_free_string") : nullptr);
  if (!invoke || !release) { std::cerr << "OSM_LIB: " << dlerror() << std::endl; std::exit(2); }
  std::thread([name, args, done] {
    char *r = invoke(name.toUtf8().constData(), args.toUtf8().constData());
    const QString s = QString::fromUtf8(r);
    release(r);
    QMetaObject::invokeMethod(qApp, [done, s] { done(s); }, Qt::QueuedConnection);
  }).detach();
}

// The `logos` object Basecamp gives a view.
class Bridge : public QObject {
  Q_OBJECT
public:
  QObject *backend = nullptr;
  Q_INVOKABLE QObject *module(const QString &n) const { return n == "lost_on_logos" ? backend : nullptr; }
  Q_INVOKABLE bool isViewModuleReady(const QString &) const { return true; }
  Q_INVOKABLE void watch(const QString &value, QJSValue ok, QJSValue = {}) {
    QTimer::singleShot(3, this, [value, ok]() mutable {
      const QJSValue r = ok.call({value});
      if (r.isError()) { std::cout << "QML error: " << r.toString().toStdString() << std::endl; ++failures; }
    });
  }
signals:
  void viewModuleReadyChanged(const QString &name, bool ready);
};

static void spin(int ms) { QElapsedTimer t; t.start(); while (t.elapsed() < ms) QCoreApplication::processEvents(QEventLoop::AllEvents, 10); }
template <class F> static bool until(F f, int ms = 30000) {
  QElapsedTimer t; t.start();
  while (!f()) { if (t.elapsed() > ms) return false; spin(10); }
  return true;
}
static QQuickView *view;
static void shot(const char *name) {
  if (qEnvironmentVariableIsEmpty("SHOTS")) return;
  spin(450);
  view->grabWindow().save(qEnvironmentVariable("SHOTS") + "/" + name + ".png");
}
static QQuickItem *find(QQuickItem *in, const QString &name) {
  if (in->objectName() == name && in->isVisible()) return in;
  for (QQuickItem *c : in->childItems()) if (auto *f = find(c, name)) return f;
  return nullptr;
}
static bool click(const char *name) {
  QQuickItem *i = nullptr;
  if (!until([&] { i = find(view->rootObject(), name); return i && i->isEnabled(); }, 5000)) return false;
  const QPointF p = i->mapToScene(QPointF(i->width() / 2, i->height() / 2));
  for (auto type : {QEvent::MouseButtonPress, QEvent::MouseButtonRelease}) {
    QMouseEvent e(type, p, view->mapToGlobal(p), Qt::LeftButton, type == QEvent::MouseButtonPress ? Qt::LeftButton : Qt::NoButton, Qt::NoModifier);
    QCoreApplication::sendEvent(view, &e);
  }
  spin(30);
  return true;
}
static int qmlWarnings = 0;
static void messages(QtMsgType, const QMessageLogContext &, const QString &m) {
  std::cout << "        " << m.toStdString() << std::endl;
  if (m.contains(".qml:") || m.contains(".js:")) ++qmlWarnings;
}

int main(int argc, char **argv) {
  QGuiApplication app(argc, argv);
  qInstallMessageHandler(messages);
  QFile rf(qEnvironmentVariable("REGISTRY_JSON"));
  if (rf.open(QIODevice::ReadOnly)) registry = QJsonDocument::fromJson(rf.readAll()).object();

  LogosModules modules;
  auto backend = std::make_unique<LostOnLogosBackend>();
  QQmlEngine::setObjectOwnership(backend.get(), QQmlEngine::CppOwnership);
  Bridge bridge;
  bridge.backend = backend.get();
  view = new QQuickView;
  view->rootContext()->setContextProperty("logos", &bridge);
  view->setResizeMode(QQuickView::SizeRootObjectToView);
  view->resize(1200, 760);
  view->setSource(QUrl::fromLocalFile(QStringLiteral(QML_DIR "/Main.qml")));
  view->show();
  check(view->status() == QQuickView::Ready, "the view loads");
  auto job = [&] { return parse(backend->jobJson()); };
  auto packs = [&] { return QJsonDocument::fromJson(backend->packsJson().toUtf8()).array(); };
  // The bar: there at once, whole-job, never backwards.
  double bar = -1; bool barFalls = false, barMissing = false; QStringList steps;
  QObject::connect(backend.get(), &LostOnLogosSimpleSource::jobJsonChanged, view, [&](const QString &j) {
    const QJsonObject o = parse(j);
    if (!o.value("active").toBool()) { bar = -1; return; }
    const double v = o.value("progress").toDouble(-1);
    barMissing |= v < 0 || v > 1;
    barFalls |= v < bar;
    bar = v;
    const QString step = QString::number(o.value("part").toInt()) + "/" + QString::number(o.value("parts").toInt()) + " " + o.value("step").toString();
    if (steps.isEmpty() || steps.last() != step) steps << step;
  });
  auto idle = [&] { return !job().value("active").toBool(); };

  backend->start(&modules);
  // LIVE_REGION=china/henan: the real registry, storage node and Geofabrik.
  if (const QString live = qEnvironmentVariable("LIVE_REGION"); !live.isEmpty()) {
    std::cout << "Live: " << live.toStdString() << std::endl;
    check(until([&] { return !backend->regionsState().isEmpty() && backend->regionsState() != "loading"; }, 180000), "the registry answers");
    std::cout << "        registry: " << backend->regionsState().toStdString() << std::endl;
    int registered = 0;
    for (const auto &r : QJsonDocument::fromJson(backend->regionsJson().toUtf8()).array()) registered += r.toObject().value("registered").toBool();
    std::cout << "        " << registered << " regions registered" << std::endl;
    shot("live-maps");
    check(backend->getRegion(live) == "", "the download starts");
    QString step;
    QElapsedTimer clock; clock.start();
    check(until([&] { if (const QString s = job().value("step").toString(); s != step) std::cout << "        " << clock.elapsed() / 1000 << " s  " << int(job().value("progress").toDouble() * 100) << "%  " << (step = s).toStdString() << std::endl; return idle(); }, 1500000), "it ends");
    check(!barFalls && !barMissing, "the bar never goes back");
    std::cout << "        " << QString(backend->jobJson()).toStdString() << std::endl;
    std::cout << "        " << QString(backend->packsJson()).toStdString() << std::endl;
    check(packs().size() == 1, "the map is playable");
    int listed = 0;
    for (const auto &v : QJsonDocument::fromJson(backend->regionsJson().toUtf8()).array())
      if (v.toObject().value("path") == live) listed = v.toObject().value("photos").toInt();
    if (packs().size() == 1 && listed > 0) {
      const int here = packs()[0].toObject().value("photos").toInt();
      std::cout << "        " << here << " of " << listed << " photos kept " << backend->jobJson().toStdString() << std::endl;
      check(here >= listed / 2, "most of them");
      const QString id = packs()[0].toObject().value("id").toString();
      backend->startGame(id, false, true);
      std::cout << "        " << parse(backend->currentRound()).value("photo").toObject().value("image").toString().size() / 1000 << " KB to the view" << std::endl;
      std::cout << "        " << backend->guess(0, 0).toStdString() << std::endl;
    }
    if (packs().size() == 1 && click("play")) {
      for (int round = 1; round <= 5; ++round) {
        until([] { return find(view->rootObject(), "guess") != nullptr; }, 5000);
        spin(300);
        shot(("live-street-" + QString::number(round)).toUtf8().constData());
        click("guessMap");
        if (round == 1) shot("live-map");
        click("guess");
        until([] { return find(view->rootObject(), "score") != nullptr; }, 5000);
        if (round == 1) shot("live-answer");
        check(click("next"), "a round is played");
      }
      shot("live-result");
    }
    check(qmlWarnings == 0, "no QML warnings");
    delete view;
    backend.reset();
    return failures ? 1 : 0;
  }

  std::cout << "Maps" << std::endl;
  check(until([&] { return backend->regionsState() == "ready"; }), "regions and registry load through osm");
  const QJsonArray regions = QJsonDocument::fromJson(backend->regionsJson().toUtf8()).array();
  check(regions.size() == 72, "all 72 regions are listed");
  shot("1-first-start");

  check(backend->getRegion("nowhere") != "", "an unknown region is refused");
  check(backend->getRegion("switzerland") == "", "a registered region starts downloading");
  check(job().value("active").toBool() && job().value("progress").toDouble(-1) >= 0, "the bar is there at once");
  check(backend->getRegion("denmark") != "", "a second download waits");
  shot("2-downloading");
  check(until(idle), "the job ends");
  std::cout << "        " << backend->jobJson().toStdString() << std::endl;
  check(packs().size() == 1 && packs()[0].toObject().value("source") == "Logos Storage", "it came from Logos Storage");
  check(packs()[0].toObject().value("photos").toInt() == 7, "its photos came with it");
  for (const QString &x : steps) std::cout << "        " << x.toStdString() << std::endl;
  check(!barFalls && !barMissing, "the bar never goes back");
  {
    int with = 0;
    for (const auto &v : QJsonDocument::fromJson(backend->regionsJson().toUtf8()).array()) with += v.toObject().value("photos").toInt() > 0;
    check(with == 2 && find(view->rootObject(), "withPhotos") && find(view->rootObject(), "withoutPhotos"), "regions with and without photos are listed apart");
  }
  check(QDir(qEnvironmentVariable("LOGOS_USER_DIR") + "/module_data/lost_on_logos/osm/maps").entryList({"*.pbf"}).isEmpty(), "the big download is deleted afterwards");

  backend->getRegion("denmark");
  check(until(idle) && packs().size() == 2 && packs()[0].toObject().value("source") == "Geofabrik", "registered but no longer stored: Geofabrik takes over");
  check(job().value("error").toString().contains("map is ready"), "its photos are gone: the map stays, with a plain message");
  {
    backend->removePack("austria");
    QElapsedTimer t; t.start();
    registry.insert("austria", QJsonObject{{"cid", "zStall"}, {"checksum", QString(32, '0')}, {"version", 20261201}});
    backend->getRegion("austria");
    check(until(idle, 60000) && packs().size() == 3 && t.elapsed() < 15000 && packs()[0].toObject().value("source") == "Geofabrik", "a storage node that never sends is given up on");
    std::cout << "        after " << t.elapsed() / 1000 << " s" << std::endl;
    storage = "down";
    backend->removePack("austria");
    calls.clear(); t.restart();
    backend->getRegion("austria");
    check(until(idle) && packs().size() == 3 && calls.count("fetch") == 1, "no storage node up: it isn't even tried");
    std::cout << "        after " << t.elapsed() << " ms" << std::endl;
    storage = "";
    backend->removePack("austria");
    registry.remove("austria");
  }
  backend->getRegion("austria");
  check(until(idle) && packs().size() == 3, "not registered: Geofabrik, through its redirect");
  backend->getRegion("belgium");
  check(until(idle) && job().value("error").toString() != "" && packs().size() == 3, "wrong bytes are refused");
  shot("2-failed-download");
  backend->getRegion("poland");
  check(until(idle) && job().value("error").toString().contains("not giving out"), "the map site has nothing: the message says so");
  backend->getRegion("norway");
  check(until(idle, 60000) && job().value("error").toString().contains("Neither"), "nothing reachable: a plain message");
  registryDown = true;
  backend->removePack("austria");
  backend->getRegion("austria");
  check(until(idle) && packs().size() == 3, "registry down: still playable from Geofabrik");
  registryDown = false;

  check(backend->importFile("/no/such/file", "") != "", "a missing file is refused");
  check(backend->importFile(QStringLiteral(QML_DIR "/Main.qml"), "Junk") == "", "a file that is not a map is tried");
  check(until(idle) && job().value("error").toString().contains("not a readable"), "and explained");
  check(backend->importFile(qEnvironmentVariable("MAP_FILE"), "My town") == "" && until(idle) && packs().size() == 4, "a local map file works");
  check(QFile::exists(qEnvironmentVariable("MAP_FILE")), "and stays where it was");
  backend->importFile(qEnvironmentVariable("MAP_FILE"), "Stop");
  backend->cancelJob();
  check(until(idle) && packs().size() <= 5, "cancelling ends the job");
  backend->removePack("file_stop");
  check(backend->removePack("../../etc") != "" && backend->startGame("../x", false, false).contains("error"), "ids are never paths");
  shot("3-maps");
  if (auto *page = find(view->rootObject(), "page"))
    for (int y : {520, 1200, 1900}) { page->setProperty("contentY", y); shot(("3-maps-" + QString::number(y)).toUtf8().constData()); }

  std::cout << "A game" << std::endl;
  check(click("play"), "Play is there");
  check(until([] { return find(view->rootObject(), "street") != nullptr; }), "the street appears");
  spin(300);
  shot("4-street");
  check(!backend->currentRound().contains("\"lat\"") && !backend->currentRound().contains("near"), "the round holds no answer");
  auto *street = find(view->rootObject(), "street");
  check(click("walk") && until([&] { return street->property("walked").toBool(); }, 2000), "walking works");
  spin(400);
  click("walk"), spin(400);
  shot("6-walked");
  QElapsedTimer t; t.start();
  for (int i = 0; i < 40; ++i) QMetaObject::invokeMethod(street, "turn", Q_ARG(QVariant, 24), Q_ARG(QVariant, 0)), spin(1);
  std::cout << "        " << t.elapsed() / 40.0 << " ms per turn" << std::endl;
  shot("5-turned");
  for (int round = 1; round <= 5; ++round) {
    check(click("guessMap"), "the map takes a pin");
    if (round == 1) shot("7-pin");
    check(click("guess"), "guessing");
    check(until([] { return find(view->rootObject(), "score") != nullptr; }, 3000), "the answer shows");
    if (round == 1) shot("8-answer");
    check(backend->guess(1, 1).contains("error"), "only one guess per round");
    check(click("next"), "on to the next");
    spin(80);
    if (round < 5) { const QString n = "street-" + QString::number(round + 1); shot(n.toUtf8().constData()); }
  }
  shot("9-result");
  check(packs()[0].toObject().value("games").toInt() == 1, "the game is counted");

  std::cout << "Rules" << std::endl;
  const QString id = packs()[0].toObject().value("id").toString();
  backend->startGame(id, true, false); const QString first = backend->currentRound();
  backend->startGame(id, true, false);
  check(first == backend->currentRound(), "the daily game is the same every time");
  backend->guess(std::nan(""), 0);
  check(backend->nextRound() != "", "no skipping without a guess");
  for (int i = 0; i < 5; ++i) backend->guess(50, 11), backend->nextRound();
  const int daily = packs()[0].toObject().value("today").toInt();
  check(daily >= 0 && backend->currentRound().contains("error"), "the daily score is kept, the game is over");
  backend->startGame(id, true, false);
  const QJsonObject perfect = parse(backend->guess(0, 0));
  backend->startGame(id, true, false);
  check(parse(backend->guess(perfect.value("lat").toDouble(), perfect.value("lon").toDouble())).value("score").toInt() == 5000, "the exact spot is 5000 points");

  std::cout << "Photos" << std::endl;
  auto swiss = [&] { for (const auto &p : packs()) if (p.toObject().value("id") == "switzerland") return p.toObject(); return QJsonObject(); };
  check(QDir(qEnvironmentVariable("LOGOS_USER_DIR") + "/module_data/lost_on_logos/photos/switzerland").removeRecursively() && !backend->startGame("switzerland", false, false).contains("error"), "drawn streets work on a map with photos");
  check(backend->startGame("switzerland", false, true).contains("error"), "no photo game without photos");
  check(backend->getPhotos("austria") != "" && backend->getPhotos("../x") != "", "none listed: a plain message");
  backend->getPhotos("denmark");
  check(until(idle) && job().value("error").toString().contains("photos could not"), "all taken down: a plain message");
  backend->getPhotos("switzerland");
  spin(60);
  backend->cancelJob();
  check(until(idle) && swiss().value("photos").toInt() == 0, "cancelling leaves nothing");
  check(backend->getPhotos("switzerland") == "" && until(idle) && swiss().value("photos").toInt() == 7, "seven good photos of nine are kept");
  view->resize(1200, 760);
  QMetaObject::invokeMethod(view->rootObject(), "play", Q_ARG(QVariant, "switzerland"), Q_ARG(QVariant, false), Q_ARG(QVariant, true));
  check(until([] { return find(view->rootObject(), "photo") != nullptr; }), "a photo round opens");
  QQuickItem *photo = find(view->rootObject(), "photo");
  spin(1200);
  shot("photo-1");
  if (photo) QMetaObject::invokeMethod(photo, "turn", Q_ARG(QVariant, -1000), Q_ARG(QVariant, 0));
  shot("photo-2-right");
  if (photo) QMetaObject::invokeMethod(photo, "turn", Q_ARG(QVariant, -1540), Q_ARG(QVariant, 220));
  shot("photo-3-back-up");
  const QString r = backend->currentRound();
  check(!r.contains("Test Person") && !r.contains("\"lat\"") && !r.contains("00000000"), "the round holds no answer or author");
  check(!QByteArray::fromBase64(parse(r).value("photo").toObject().value("image").toString().section(',', 1).toLatin1()).contains("SECRETPLACE"), "the camera's notes are gone from the file");
  check(click("guessMap") && click("guess") && until([] { return find(view->rootObject(), "credit") != nullptr; }, 3000), "the photographer is credited with the answer");
  shot("photo-4-answer");
  check(until([] { return find(view->rootObject(), "score") != nullptr; }, 1000), "with a score");
  backend->startGame("switzerland", false, false);
  view->resize(420, 760);
  shot("10-narrow");
  {
    LostOnLogosBackend again;
    check(QJsonDocument::fromJson(again.packsJson().toUtf8()).array().size() == packs().size() &&
          QJsonDocument::fromJson(again.packsJson().toUtf8()).array()[0].toObject().value("today").toInt() == daily, "maps and scores survive a restart");
  }
  check(!calls.contains("host") && !calls.contains("register") && !calls.contains("sign_tx"), "osm is only ever read from");
  check(qmlWarnings == 0, "no QML warnings");
  delete view;
  backend.reset();
  std::cout << (failures ? "FAILED: " + std::to_string(failures) : std::string("all app tests passed")) << std::endl;
  return failures ? 1 : 0;
}
#include "main.moc"
