#include "lost_on_logos_backend.h"

#include <algorithm>
#include <cmath>
#include <iostream>
#include <memory>

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QBuffer>
#include <QHostAddress>
#include <QHostInfo>
#include <QImage>
#include <QImageReader>
#include <QJsonDocument>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QPointer>
#include <QRandomGenerator>
#include <QRegularExpression>
#include <QSaveFile>
#include <QStandardPaths>
#include <QTimer>
#include <QUrl>

#include "logos_sdk.h" // LogosModules, behind modules(): the typed osm wrapper

#include "lol_core/game.h"
#include "lol_core/pack.h"
#include "lol_core/pbf.h"

#ifndef LOST_ON_LOGOS_VERSION
#define LOST_ON_LOGOS_VERSION "dev"
#endif

namespace {

double bytesOf(const QJsonArray &photos) {
  double n = 0;
  for (const auto &v : photos) n += v.toObject().value("bytes").toDouble();
  return n;
}

// The osm registry on the Logos testnet (logos-osm README, "Deployed on the
// public LEZ testnet"). LOST_ON_LOGOS_REGISTRY overrides it after a redeploy.
const char *kRegistry = "e5f426063b8c8092fecb95f6459cbe728df5879574245bcca252cb1ce5842ca0";
const char *kSession = "lost_on_logos"; // our own session: osm_app keeps its settings
// For downloads straight from Geofabrik. osm always tries storage first, and a
// dead node costs it minutes of retries; this session's storage is an empty one
// in memory, which answers "not here" at once.
const char *kDirect = "lost_on_logos_direct";

void log(const QString &s) { std::cerr << "[lost_on_logos] " << s.toStdString() << std::endl; }

QString compact(const QJsonObject &o) { return QString::fromUtf8(QJsonDocument(o).toJson(QJsonDocument::Compact)); }
QString compact(const QJsonArray &a) { return QString::fromUtf8(QJsonDocument(a).toJson(QJsonDocument::Compact)); }
QString error(const QString &message) { return compact(QJsonObject{{"error", message}}); }

QString idFor(const QString &region) {
  QString id = region.toLower();
  id.replace(QRegularExpression(QStringLiteral("[^a-z0-9]+")), QStringLiteral("_"));
  return id.left(80);
}

QString today() { return QDateTime::currentDateTimeUtc().toString(QStringLiteral("yyyy-MM-dd")); }

QString versionText(const QJsonValue &v) {
  if (v.isString()) return v.toString();
  return v.isDouble() ? QString::number(qint64(v.toDouble())) : QString();
}

} // namespace

LostOnLogosBackend::LostOnLogosBackend() {
  setAppVersion(QStringLiteral(LOST_ON_LOGOS_VERSION));
  m_poll = new QTimer(this);
  m_poll->setInterval(1000);
  m_poll->setSingleShot(true);
  QObject::connect(m_poll, &QTimer::timeout, this, [this] { pollFetch(); });
  m_photoWorkers.setMaxThreadCount(1);
  QImageReader::setAllocationLimit(512); // MB; a 360 degree photo is big
  m_stats = readJson(dataDir() + QStringLiteral("/stats.json"));
  publishPacks();
}

LostOnLogosBackend::~LostOnLogosBackend() {
  m_cancel = true;
  if (m_builder.joinable()) m_builder.join();
  m_photoWorkers.waitForDone();
}

void LostOnLogosBackend::onContextReady() {
  // Not from inside the host's callback: the first osm call may load a module.
  QTimer::singleShot(0, this, [this] { refreshRegions(); });
}

// ── The osm module ──────────────────────────────────────────────────────────

void LostOnLogosBackend::osm(const QString &op, QJsonObject args, OsmDone done, const char *session) {
  args.insert(QStringLiteral("session"), QString::fromLatin1(session ? session : kSession));
  QPointer<LostOnLogosBackend> self(this);
  modules().osm.invokeOpJsonAsync(op, compact(args), [self, op, done](QString reply) {
    if (!self) return;
    const QJsonObject o = QJsonDocument::fromJson(reply.toUtf8()).object();
    if (o.value(QStringLiteral("ok")).toBool()) {
      done(o.value(QStringLiteral("result")).toObject(), {});
      return;
    }
    QString e = o.value(QStringLiteral("error")).toString();
    if (e.isEmpty()) e = QStringLiteral("the OSM module did not answer");
    log(op + QStringLiteral(": ") + e);
    done({}, e);
  });
}

void LostOnLogosBackend::withSession(std::function<void(const QString &)> then, bool direct) {
  if (direct ? m_directOpen : m_sessionOpen) { then({}); return; }
  const QString dir = dataDir() + QStringLiteral("/osm");
  QDir().mkpath(dir);
  QJsonObject args{{"state_path", dir + (direct ? QStringLiteral("/direct.json") : QStringLiteral("/state.json"))},
                   {"cache_dir", dir + QStringLiteral("/maps")},
                   {"program_account_hex", qEnvironmentVariable("LOST_ON_LOGOS_REGISTRY", QString::fromLatin1(kRegistry))}};
  if (qEnvironmentVariableIsSet("LOST_ON_LOGOS_STORAGE")) args.insert("storage_url", qEnvironmentVariable("LOST_ON_LOGOS_STORAGE"));
  if (qEnvironmentVariableIsSet("LOST_ON_LOGOS_GEOFABRIK")) args.insert("geofabrik_url", qEnvironmentVariable("LOST_ON_LOGOS_GEOFABRIK"));
  if (direct) args.insert("memory", true);
  osm(QStringLiteral("open"), args, [this, then, direct](const QJsonObject &, const QString &e) {
    (direct ? m_directOpen : m_sessionOpen) = e.isEmpty();
    then(e);
  }, direct ? kDirect : kSession);
}

QString LostOnLogosBackend::refreshRegions() {
  if (m_loadingRegions) return {};
  m_loadingRegions = true;
  setRegionsState(QStringLiteral("loading"));
  osm(QStringLiteral("regions"), {}, [this](const QJsonObject &r, const QString &e) {
    if (!e.isEmpty()) {
      m_loadingRegions = false;
      setRegionsState(e);
      return;
    }
    QJsonArray list;
    for (const auto &v : r.value(QStringLiteral("regions")).toArray()) {
      const QJsonObject o = v.toObject();
      const QJsonArray photos = photosFor(idFor(o.value("path").toString()), {});
      list.append(QJsonObject{{"photos", photos.size()}, {"photosSize", bytesOf(photos)}, {"path", o.value("path")}, {"name", o.value("name")}, {"parent", o.value("parent")}, {"url", o.value("pbf_url")}});
    }
    m_regions = list;
    publishRegions();
    withSession([this](const QString &e2) {
      if (e2.isEmpty()) { loadStatuses(0); return; }
      m_loadingRegions = false;
      setRegionsState(e2);
    });
  });
  return {};
}

// The registry, a dozen regions at a time: each call must answer within the
// module call timeout even on a slow connection.
void LostOnLogosBackend::loadStatuses(int from) {
  constexpr int kStep = 12;
  if (from >= m_regions.size()) {
    m_loadingRegions = false;
    setRegionsState(QStringLiteral("ready"));
    loadSizes();
    return;
  }
  QStringList paths;
  for (int i = from; i < std::min<int>(from + kStep, int(m_regions.size())); ++i)
    paths << m_regions.at(i).toObject().value("path").toString();
  osm(QStringLiteral("lookup_bulk"), {{"regions", paths.join(',')}}, [this, from](const QJsonObject &r, const QString &e) {
    const QJsonObject statuses = r.value(QStringLiteral("statuses")).toObject();
    if (!e.isEmpty() || (!statuses.isEmpty() && r.value(QStringLiteral("error_count")).toInt() >= statuses.size())) {
      // Offline or no testnet: the list still works, maps come from Geofabrik.
      m_loadingRegions = false;
      setRegionsState(QStringLiteral("could not read the registry on the Logos testnet"));
      loadSizes();
      return;
    }
    for (int i = 0; i < m_regions.size(); ++i) {
      QJsonObject o = m_regions.at(i).toObject();
      const QJsonObject s = statuses.value(o.value("path").toString()).toObject();
      if (s.isEmpty()) continue;
      o.insert("registered", s.value("registered").toBool());
      o.insert("version", versionText(s.value("latest")));
      m_regions.replace(i, o);
    }
    publishRegions();
    loadStatuses(from + kStep);
  });
}

void LostOnLogosBackend::loadSizes() {
  osm(QStringLiteral("sizes"), {}, [this](const QJsonObject &r, const QString &e) {
    if (!e.isEmpty()) return; // sizes are a courtesy
    const QJsonObject sizes = r.value(QStringLiteral("sizes")).toObject();
    for (int i = 0; i < m_regions.size(); ++i) {
      QJsonObject o = m_regions.at(i).toObject();
      const QJsonValue v = sizes.value(o.value("path").toString());
      const double n = v.isObject() ? v.toObject().value("bytes").toDouble() : v.toDouble();
      if (n > 0) o.insert("size", n), m_regions.replace(i, o);
    }
    publishRegions();
  });
}

void LostOnLogosBackend::publishRegions() {
  QJsonArray out;
  for (const auto &v : m_regions) {
    QJsonObject o = v.toObject();
    o.insert("installed", QFile::exists(packDir(idFor(o.value("path").toString())) + QStringLiteral("/pack.json")));
    out.append(o);
  }
  setRegionsJson(compact(out));
}

// ── Getting a map ───────────────────────────────────────────────────────────
//
//   registry → checksum and CID → Logos Storage ─┐
//        └─ not there / not registered:          ├→ build the pack → photos
//           Geofabrik's own checksum → Geofabrik ┘
//
// Every download goes through the osm module, which refuses bytes that don't
// match the checksum.

void LostOnLogosBackend::beginJob(const QString &region, const QString &name) {
  const int serial = m_job.serial + 1;
  m_job = Job();
  m_job.active = true, m_job.serial = serial, m_job.region = region, m_job.name = name;
  m_cancel = false;
}

// One bar for the whole job, by bytes, that never goes back.
void LostOnLogosBackend::setStep(Part part, const QString &step, double done, const QString &detail) {
  const bool map = m_job.mapBytes > 0;
  const double weights[] = {map ? 0.02 * m_job.mapBytes : 0, m_job.mapBytes, map ? 0.12 * m_job.mapBytes : m_job.photoBytes > 0 ? 0 : 1, m_job.photoBytes};
  double before = 0, all = 0;
  int parts = 0, at = 0;
  for (int i = 0; i < 4; ++i) {
    if (i < part) before += weights[i];
    all += weights[i];
    if (weights[i] > 0) ++parts;
    if (i == part) at = parts;
  }
  m_job.shown = std::clamp((before + weights[part] * std::clamp(done, 0.0, 1.0)) / std::max(1.0, all), m_job.shown, 1.0);
  setJobJson(compact(QJsonObject{{"active", true}, {"name", m_job.name}, {"region", m_job.region}, {"step", step}, {"part", at},
                                 {"parts", parts}, {"progress", m_job.shown}, {"detail", detail}}));
}

void LostOnLogosBackend::failJob(const QString &message) {
  m_poll->stop();
  if (m_job.ownFile && !m_job.file.isEmpty()) QFile::remove(m_job.file);
  m_job.active = false;
  if (!message.isEmpty()) log(m_job.name + QStringLiteral(": ") + message);
  setJobJson(compact(QJsonObject{{"active", false}, {"name", m_job.name}, {"error", message}}));
}

QString LostOnLogosBackend::getRegion(QString path) {
  if (m_job.active) return QStringLiteral("Another map is being prepared. Wait for it or cancel it first.");
  for (const auto &v : m_regions) {
    const QJsonObject o = v.toObject();
    if (o.value("path").toString() != path) continue;
    beginJob(path, o.value("name").toString());
    m_job.mapBytes = std::max(1e6, o.value("size").toDouble(2e8)); // sizes may not be in yet
    m_job.photoBytes = o.value("photosSize").toDouble();
    setStep(Find, QStringLiteral("Looking it up on Logos"));
    const int serial = m_job.serial;
    withSession([this, serial](const QString &e) {
      if (serial != m_job.serial || !m_job.active) return;
      if (e.isEmpty()) lookUp();
      else failJob(e);
    });
    return {};
  }
  return QStringLiteral("Unknown region.");
}

void LostOnLogosBackend::lookUp() {
  const int serial = m_job.serial;
  osm(QStringLiteral("lookup"), {{"region", m_job.region}}, [this, serial](const QJsonObject &r, const QString &e) {
    if (serial != m_job.serial || !m_job.active) return;
    const QJsonObject latest = r.value(QStringLiteral("latest")).toObject();
    const QString cid = latest.value("cid").toString(), md5 = latest.value("checksum").toString();
    if (!e.isEmpty() || cid.isEmpty() || md5.isEmpty()) {
      fetchDirect(e.contains(QStringLiteral("not registered")) ? QStringLiteral("nobody hosts it on Logos yet")
                                                               : QStringLiteral("the registry could not be read"));
      return;
    }
    m_job.version = versionText(latest.value("version"));
    m_job.source = QStringLiteral("Logos Storage");
    setStep(Find, QStringLiteral("Looking for a storage node"), 0.4);
    askStorage(cid, md5);
  });
}

// Does a storage node send this file? Its first bytes are asked for here, with
// a short limit, before osm starts the download: osm retries a dead node for two
// minutes, can't be interrupted while a node stays silent, and runs one download
// at a time.
void LostOnLogosBackend::askStorage(const QString &cid, const QString &md5) {
  const int serial = m_job.serial;
  osm(QStringLiteral("storage_status"), {}, [this, serial, cid, md5](const QJsonObject &r, const QString &e) {
    if (serial != m_job.serial || !m_job.active) return;
    const bool local = r.value("local_reachable").toBool();
    const QUrl url(r.value("read_url").toString() + QStringLiteral("/api/storage/v1/data/") + cid + QStringLiteral("/network/stream"));
    const bool up = local || r.value("public_reachable").toBool() || r.value("source").toString() == QLatin1String("configured");
    static const QRegularExpression plain(QStringLiteral("^[A-Za-z0-9]+$"));
    if (!e.isEmpty() || !up || !url.isValid() || !plain.match(cid).hasMatch()) {
      fetchDirect(QStringLiteral("no Logos Storage node is up right now"));
      return;
    }
    setStep(Find, QStringLiteral("Looking for the map on Logos Storage"), 0.6);
    if (!m_net) m_net = new QNetworkAccessManager(this);
    QNetworkReply *reply = m_net->get(QNetworkRequest(url));
    auto answer = [this, serial, reply, cid, md5, over = std::make_shared<bool>(false)](bool sends) {
      if (*over) return;
      *over = true;
      reply->abort(); // the first bytes were all that was wanted
      reply->deleteLater();
      if (serial != m_job.serial || !m_job.active) return;
      if (!sends) { fetchDirect(QStringLiteral("no Logos Storage node is sending it right now")); return; }
      setStep(Map, QStringLiteral("Connecting to Logos Storage"));
      fetch(cid, md5);
    };
    QObject::connect(reply, &QNetworkReply::readyRead, this, [reply, answer] {
      answer(reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt() == 200);
    });
    QObject::connect(reply, &QNetworkReply::finished, this, [answer] { answer(false); });
    // Your own node first has to find others that hold the file.
    QTimer::singleShot(local ? 60000 : 8000, reply, [answer] { answer(false); });
  });
}

void LostOnLogosBackend::fetch(const QString &cid, const QString &md5) {
  const int serial = m_job.serial;
  // On the first attempt storage only: osm's own fallback compares today's
  // Geofabrik file with the registered checksum, which fails (after a full
  // download) as soon as Geofabrik has published a newer one.
  const QJsonObject args{{"region", m_job.region}, {"cid", cid}, {"md5_hex", md5}, {"job", true}, {"storage_only", !m_job.direct}};
  osm(QStringLiteral("fetch"), args, [this, serial, cid, md5](const QJsonObject &r, const QString &e) {
    const QString id = r.value(QStringLiteral("job_id")).toString();
    if (serial != m_job.serial || !m_job.active) { // cancelled while starting
      if (!id.isEmpty()) osm(QStringLiteral("cancel_job"), {{"job_id", id}}, [](const QJsonObject &, const QString &) {});
      return;
    }
    if (e.contains(QStringLiteral("already running")) && ++m_job.waits < 60) {
      setStep(Map, QStringLiteral("Waiting for the last download to stop"));
      QTimer::singleShot(3000, this, [this, serial, cid, md5] { if (serial == m_job.serial && m_job.active) fetch(cid, md5); });
      return;
    }
    if (!e.isEmpty() || id.isEmpty()) { failJob(e.isEmpty() ? QStringLiteral("the download did not start") : e); return; }
    m_job.osmJob = id;
    m_job.misses = 0;
    m_poll->start();
  }, m_job.direct ? kDirect : kSession);
}

void LostOnLogosBackend::pollFetch() {
  if (!m_job.active || m_job.osmJob.isEmpty()) return;
  const int serial = m_job.serial;
  osm(QStringLiteral("job_status"), {{"job_id", m_job.osmJob}}, [this, serial](const QJsonObject &r, const QString &e) {
    if (serial != m_job.serial || !m_job.active) return;
    if (!e.isEmpty()) {
      if (++m_job.misses > 20) failJob(e);
      else m_poll->start();
      return;
    }
    m_job.misses = 0;
    const QString state = r.value("state").toString();
    if (state == QLatin1String("done")) {
      const QJsonObject result = r.value("result").toObject();
      m_job.file = result.value("path").toString();
      m_job.ownFile = true;
      if (m_job.file.isEmpty()) { failJob(QStringLiteral("the OSM module returned no file")); return; }
      build();
    } else if (state == QLatin1String("error")) {
      const QString why = r.value("error").toString();
      log(why);
      if (!m_job.direct) fetchDirect(QStringLiteral("no Logos Storage node is serving it right now"));
      else if (why.contains(QStringLiteral("checksum")))
        failJob(QStringLiteral("The file that arrived does not match its checksum, so it was not used. Try again later."));
      else if (++m_job.retries <= 3) {
        const int again = m_job.serial;
        QTimer::singleShot(2000, this, [this, again] { if (again == m_job.serial && m_job.active) fetch(QStringLiteral("none"), m_job.md5); });
      } else failJob(QStringLiteral("The download failed: ") + why);
    } else if (state == QLatin1String("cancelled")) {
      failJob({});
    } else {
      const QJsonObject p = r.value("progress").toObject();
      const double done = p.value("done").toDouble(), total = p.value("total").toDouble();
      const QString mb = done > 0 ? QStringLiteral("%1 MB").arg(done / 1e6, 0, 'f', 0) + (total > 0 ? QStringLiteral(" of %1 MB").arg(total / 1e6, 0, 'f', 0) : QString()) : QString();
      const QString from = m_job.direct ? QStringLiteral("Geofabrik") : QStringLiteral("Logos Storage");
      if (done > 0) setStep(Map, QStringLiteral("Downloading the map from ") + from, done / (total > 0 ? total : m_job.mapBytes), mb);
      else setStep(Map, QStringLiteral("Connecting to ") + from);
      m_poll->start();
    }
  });
}

// Straight from Geofabrik, the registry's own source. Its published checksum is
// read here; the osm module does the download and the check.
void LostOnLogosBackend::fetchDirect(const QString &why) {
  m_job.direct = true;
  m_job.osmJob.clear();
  m_job.version.clear();
  m_job.source = QStringLiteral("Geofabrik");
  log(m_job.name + QStringLiteral(": using Geofabrik, ") + why);
  setStep(Find, QStringLiteral("Asking Geofabrik"), 0.8, why);
  QString url;
  for (const auto &v : m_regions)
    if (v.toObject().value("path").toString() == m_job.region) url = v.toObject().value("url").toString();
  if (const QString base = qEnvironmentVariable("LOST_ON_LOGOS_GEOFABRIK"); !base.isEmpty())
    url.replace(QStringLiteral("https://download.geofabrik.de"), base);
  readChecksum(url + QStringLiteral(".md5"), 1);
}

void LostOnLogosBackend::readChecksum(const QString &url, int attempt, const QString &ipv4, int hops) {
  if (!m_net) m_net = new QNetworkAccessManager(this);
  QNetworkRequest req{QUrl(url)};
  if (!ipv4.isEmpty()) { // same server, same certificate check, other address
    QUrl direct(url);
    const QString host = direct.host();
    direct.setHost(ipv4);
    req.setUrl(direct);
    req.setPeerVerifyName(host);
    req.setRawHeader("Host", host.toLatin1());
    req.setAttribute(QNetworkRequest::Http2AllowedAttribute, false);
  }
  req.setTransferTimeout(8000);
  req.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::ManualRedirectPolicy);
  req.setHeader(QNetworkRequest::UserAgentHeader, QStringLiteral("LostOnLogos/" LOST_ON_LOGOS_VERSION));
  QNetworkReply *reply = m_net->get(req);
  const int serial = m_job.serial;
  QObject::connect(reply, &QNetworkReply::finished, this, [this, reply, serial, url, attempt, ipv4, hops] {
    reply->deleteLater();
    if (serial != m_job.serial || !m_job.active) return;
    // Followed by hand, to stay with a server that answers. Same site only.
    const QUrl moved = reply->attribute(QNetworkRequest::RedirectionTargetAttribute).toUrl();
    if (!moved.isEmpty() && hops < 5) {
      const QUrl to = QUrl(url).resolved(moved);
      if (to.host() == QUrl(url).host() && to.scheme() == QUrl(url).scheme()) {
        readChecksum(to.toString(), attempt, ipv4, hops + 1);
        return;
      }
    }
    // No answer at all (as opposed to "no such file"): one of the site's servers
    // may be refusing, or its IPv6 address unreachable from here. Try each IPv4
    // address in turn.
    const bool answered = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).isValid();
    if (reply->error() == QNetworkReply::ConnectionRefusedError) m_job.refused = true;
    if (!answered && attempt < 7) {
      log(url + QStringLiteral(": ") + reply->errorString() + QStringLiteral(", trying again"));
      QTimer::singleShot(std::min(attempt, 3) * 1000, this, [this, serial, url, attempt] {
        if (serial != m_job.serial || !m_job.active) return;
        QHostInfo::lookupHost(QUrl(url).host(), this, [this, serial, url, attempt](const QHostInfo &info) {
          if (serial != m_job.serial || !m_job.active) return;
          QStringList ipv4;
          for (const QHostAddress &a : info.addresses())
            if (a.protocol() == QAbstractSocket::IPv4Protocol) ipv4 << a.toString();
          ipv4.sort(); // the answer's order may change from one lookup to the next
          log(QStringLiteral("addresses: ") + ipv4.join(QStringLiteral(", ")));
          readChecksum(url, attempt + 1, ipv4.isEmpty() ? QString() : ipv4.at((attempt - 1) % ipv4.size()));
        });
      });
      return;
    }
    const QString md5 = QString::fromLatin1(reply->isOpen() ? reply->read(256) : QByteArray()).section(' ', 0, 0).trimmed();
    static const QRegularExpression hex(QStringLiteral("^[0-9a-f]{32}$"));
    if (reply->error() != QNetworkReply::NoError || !hex.match(md5).hasMatch()) {
      log(reply->url().toString() + QStringLiteral(": ") + (reply->error() != QNetworkReply::NoError ? reply->errorString() : QStringLiteral("not a checksum")));
      // Refused means a server was there and said no, so the connection is fine.
      failJob(reply->error() == QNetworkReply::ConnectionRefusedError || m_job.refused || answered
                  ? QStringLiteral("Geofabrik, where this map comes from, is not giving out downloads right now. Try again in a few minutes.")
                  : QStringLiteral("Neither Logos Storage nor Geofabrik could be reached. Check your connection and try again."));
      return;
    }
    if (const auto date = reply->header(QNetworkRequest::LastModifiedHeader).toDateTime(); date.isValid())
      m_job.version = date.toUTC().toString(QStringLiteral("yyyyMMdd"));
    m_job.md5 = md5;
    const int serial = m_job.serial;
    withSession([this, serial](const QString &e) {
      if (serial != m_job.serial || !m_job.active) return;
      if (e.isEmpty()) fetch(QStringLiteral("none"), m_job.md5); // no CID: osm goes to Geofabrik
      else failJob(e);
    }, true);
  });
}

QString LostOnLogosBackend::importFile(QString file, QString name) {
  if (m_job.active) return QStringLiteral("Another map is being prepared. Wait for it or cancel it first.");
  file = file.trimmed();
  if (file.startsWith(QLatin1String("file:"))) file = QUrl(file).toLocalFile();
  if (file.startsWith(QLatin1String("~/"))) file = QDir::homePath() + file.mid(1);
  const QFileInfo info(file);
  if (!info.isFile() || !info.isReadable()) return QStringLiteral("There is no readable file at that path.");
  name = name.trimmed();
  if (name.isEmpty()) name = info.fileName().section(QStringLiteral(".osm"), 0, 0).remove(QStringLiteral("-latest"));
  name = name.left(60);
  if (idFor(name).remove('_').isEmpty()) name = QStringLiteral("My map ") + name;
  beginJob(QStringLiteral("file/") + name, name);
  m_job.version = info.lastModified().toUTC().toString(QStringLiteral("yyyyMMdd"));
  m_job.source = QStringLiteral("your file");
  m_job.file = info.absoluteFilePath();
  build();
  return {};
}

void LostOnLogosBackend::build() {
  if (m_builder.joinable()) m_builder.join(); // the previous one has finished
  setStep(Build, QStringLiteral("Finding places to get lost in"));
  lol::PackOptions o;
  o.region = m_job.region.toStdString(), o.name = m_job.name.toStdString();
  o.version = m_job.version.toStdString(), o.source = m_job.source.toStdString();
  const std::string file = QFile::encodeName(m_job.file).toStdString(), dir = QFile::encodeName(packDir(idFor(m_job.region))).toStdString();
  QDir().mkpath(dataDir() + QStringLiteral("/packs"));
  m_builder = std::thread([this, o, file, dir] {
    QString error;
    bool cancelled = false;
    try {
      lol::buildPack(file, dir, o, [this](double p) {
        QMetaObject::invokeMethod(this, [this, p] {
          if (m_job.active) setStep(Build, QStringLiteral("Finding places to get lost in"), p);
        }, Qt::QueuedConnection);
      }, &m_cancel);
    } catch (const lol::Cancelled &) {
      cancelled = true;
    } catch (const std::exception &e) {
      error = QString::fromUtf8(e.what());
    }
    QMetaObject::invokeMethod(this, [this, error, cancelled] { finishBuild(error, cancelled); }, Qt::QueuedConnection);
  });
}

void LostOnLogosBackend::finishBuild(const QString &error, bool cancelled) {
  if (cancelled || !error.isEmpty()) {
    failJob(cancelled ? QString() : QStringLiteral("Could not use this map: ") + error);
    return;
  }
  if (m_job.ownFile) QFile::remove(m_job.file); // hundreds of MB; the pack is enough to play
  m_job.file.clear();
  publishPacks(); // from here on it can be played, on drawn streets
  publishRegions();
  const QString id = idFor(m_job.region);
  const QJsonArray photos = m_job.photoBytes > 0 ? photosFor(id, {}) : QJsonArray();
  if (!photos.isEmpty()) {
    startPhotos(id, photos);
    return;
  }
  m_job.active = false;
  setJobJson(QStringLiteral("{}"));
}

QString LostOnLogosBackend::cancelJob() {
  if (!m_job.active) return {};
  m_cancel = true;
  if (!m_photos.id.isEmpty()) { // keeps nothing half-done
    QDir(photoDir(m_photos.id)).removeRecursively();
    m_photos = Photos();
    failJob({});
    return {};
  }
  if (m_builder.joinable() && !m_job.file.isEmpty()) return {}; // finishBuild() reports it
  if (!m_job.osmJob.isEmpty()) osm(QStringLiteral("cancel_job"), {{"job_id", m_job.osmJob}}, [](const QJsonObject &, const QString &) {});
  failJob({});
  return {};
}

// ── Photos ──────────────────────────────────────────────────────────────────

QJsonArray LostOnLogosBackend::photosFor(const QString &id, const QJsonObject &pack) const {
  const QString lists = qEnvironmentVariable("LOST_ON_LOGOS_PHOTOS", QStringLiteral(":/photos"));
  if (!id.startsWith(QLatin1String("file_"))) return readJson(lists + '/' + id + QStringLiteral(".json")).value("photos").toArray();
  // A map from a file: every listed photo that lies on it.
  const QJsonArray box = pack.value("map").toObject().value("box").toArray();
  QJsonArray out;
  for (const QString &name : QDir(lists).entryList({QStringLiteral("*.json")}, QDir::Files, QDir::Name))
    for (const auto &v : readJson(lists + '/' + name).value("photos").toArray()) {
      const double lat = v.toObject().value("lat").toDouble(), lon = v.toObject().value("lon").toDouble();
      if (lon > box.at(0).toDouble() && lat > box.at(1).toDouble() && lon < box.at(2).toDouble() && lat < box.at(3).toDouble()) out.append(v);
    }
  return out.size() >= lol::kRounds ? out : QJsonArray();
}

QJsonArray LostOnLogosBackend::photosHere(const QString &id) const {
  return readJson(photoDir(id) + QStringLiteral("/photos.json")).value("photos").toArray();
}

QString LostOnLogosBackend::getPhotos(QString id) {
  if (m_job.active) return QStringLiteral("Another map is being prepared. Wait for it or cancel it first.");
  if (id.isEmpty() || id != idFor(id)) return QStringLiteral("Unknown map.");
  const QJsonObject pack = readJson(packDir(id) + QStringLiteral("/pack.json"));
  const QJsonArray photos = photosFor(id, pack);
  if (photos.isEmpty()) return QStringLiteral("There are no photos listed for this map yet.");
  beginJob(QStringLiteral("photos/") + id, pack.value("name").toString() + QStringLiteral(" photos"));
  m_job.photoBytes = bytesOf(photos);
  startPhotos(id, photos);
  return {};
}

void LostOnLogosBackend::startPhotos(const QString &id, const QJsonArray &photos) {
  m_photos = Photos();
  m_photos.id = id, m_photos.todo = photos, m_photos.all = int(photos.size());
  QDir(photoDir(id)).removeRecursively();
  if (!QDir().mkpath(photoDir(id))) { m_photos = Photos(); failJob(QStringLiteral("Cannot write to the disk.")); return; }
  nextPhoto();
}

// One at a time: these servers are run by volunteers and public bodies.
void LostOnLogosBackend::nextPhoto() {
  if (m_photos.todo.isEmpty()) {
    const QString id = m_photos.id;
    const QJsonArray done = m_photos.done;
    m_photos = Photos();
    QSaveFile f(photoDir(id) + QStringLiteral("/photos.json"));
    if (done.size() < lol::kRounds) {
      QDir(photoDir(id)).removeRecursively();
      failJob(QStringLiteral("The map is ready, but its photos could not be downloaded. Press Get photos to try again."));
    } else if (!f.open(QIODevice::WriteOnly) || f.write(QJsonDocument(QJsonObject{{"photos", done}}).toJson()) < 0 || !f.commit()) {
      failJob(QStringLiteral("Could not save the photos - is the disk full?"));
    } else {
      m_job.active = false;
      setJobJson(QStringLiteral("{}"));
    }
    publishPacks();
    return;
  }
  const int seen = m_photos.all - int(m_photos.todo.size());
  setStep(Photo, QStringLiteral("Downloading photos from Panoramax"), double(seen) / m_photos.all, QStringLiteral("%1 of %2").arg(seen + 1).arg(m_photos.all));

  const QJsonObject photo = m_photos.todo.first().toObject();
  auto skip = [this] { m_photos.todo.removeFirst(); m_photos.attempt = 0; ++m_photos.failed; nextPhoto(); };
  static const QRegularExpression uuid(QStringLiteral("^[0-9a-f-]{36}$"));
  QUrl url(photo.value("url").toString());
  const QString base = qEnvironmentVariable("LOST_ON_LOGOS_PANORAMAX"); // tests
  if (!base.isEmpty()) url = QUrl(base + url.path());
  if ((url.scheme() != QLatin1String("https") && base.isEmpty()) || !uuid.match(photo.value("id").toString()).hasMatch()) {
    QTimer::singleShot(0, this, skip);
    return;
  }
  if (!m_net) m_net = new QNetworkAccessManager(this);
  QNetworkRequest req(url);
  req.setTransferTimeout(30000);
  req.setHeader(QNetworkRequest::UserAgentHeader, QStringLiteral("LostOnLogos/" LOST_ON_LOGOS_VERSION " (+https://github.com/bristinWild/lost-on-logos)"));
  QNetworkReply *reply = m_net->get(req);
  constexpr qint64 kMost = 16 * 1024 * 1024;
  QObject::connect(reply, &QNetworkReply::downloadProgress, reply, [reply](qint64 got, qint64) { if (got > kMost) reply->abort(); });
  const int serial = m_job.serial;
  QObject::connect(reply, &QNetworkReply::finished, this, [this, reply, serial, photo, skip] {
    reply->deleteLater();
    if (serial != m_job.serial || !m_job.active) return;
    const int code = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    if (reply->error() == QNetworkReply::NoError && code == 200) { keepPhoto(photo, reply->readAll()); return; }
    log(reply->url().toString() + QStringLiteral(": ") + reply->errorString());
    const bool gone = code >= 400 && code < 500 && code != 429;
    if (gone || ++m_photos.attempt >= 3) { skip(); return; } // taken down, or its server is
    const int wait = std::clamp(reply->rawHeader("Retry-After").toInt(), 2, 120);
    QTimer::singleShot(wait * 1000, this, [this, serial] { if (serial == m_job.serial && m_job.active) nextPhoto(); });
  });
}

// Checked, brought to the size Basecamp can show, and saved again, which also
// removes the camera's own notes such as its position.
void LostOnLogosBackend::keepPhoto(const QJsonObject &photo, const QByteArray &bytes) {
  const int serial = m_job.serial;
  const QString file = photoDir(m_photos.id) + '/' + photo.value("id").toString() + QStringLiteral(".jpg");
  m_photoWorkers.start([this, serial, photo, bytes, file] {
    QByteArray copy = bytes;
    QBuffer in(&copy);
    in.open(QIODevice::ReadOnly);
    QImageReader reader(&in, "jpeg");
    const QSize size = reader.size();
    bool ok = size.width() >= 3000 && size.width() <= 20000 && std::abs(size.width() - 2 * size.height()) <= size.width() / 50;
    if (ok) {
      reader.setScaledSize(QSize(4096, 2048));
      const QImage image = reader.read();
      QByteArray out;
      for (int quality : {86, 72, 55}) {
        out.clear();
        QBuffer buffer(&out);
        buffer.open(QIODevice::WriteOnly);
        if (image.isNull() || !image.save(&buffer, "jpg", quality)) { out.clear(); break; }
        if (out.size() < 5 * 1024 * 1024) break;
      }
      QSaveFile f(file);
      ok = !out.isEmpty() && f.open(QIODevice::WriteOnly) && f.write(out) == out.size() && f.commit();
    }
    QMetaObject::invokeMethod(this, [this, serial, photo, ok, file] {
      if (serial != m_job.serial || !m_job.active) { QFile::remove(file); return; }
      m_photos.todo.removeFirst();
      m_photos.attempt = 0;
      if (ok) m_photos.done.append(photo);
      else ++m_photos.failed;
      nextPhoto();
    }, Qt::QueuedConnection);
  });
}

// ── Packs ───────────────────────────────────────────────────────────────────

QString LostOnLogosBackend::dataDir() const {
  const QString user = qEnvironmentVariable("LOGOS_USER_DIR");
  if (!user.isEmpty()) return user + QStringLiteral("/module_data/lost_on_logos");
  return QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + QStringLiteral("/lost_on_logos");
}

QString LostOnLogosBackend::packDir(const QString &id) const { return dataDir() + QStringLiteral("/packs/") + id; }
QString LostOnLogosBackend::photoDir(const QString &id) const { return dataDir() + QStringLiteral("/photos/") + id; }

QJsonObject LostOnLogosBackend::readJson(const QString &file) const {
  QFile f(file);
  if (!f.open(QIODevice::ReadOnly)) return {};
  return QJsonDocument::fromJson(f.readAll()).object();
}

void LostOnLogosBackend::saveStats() {
  QDir().mkpath(dataDir());
  QSaveFile f(dataDir() + QStringLiteral("/stats.json"));
  if (!f.open(QIODevice::WriteOnly) || f.write(QJsonDocument(m_stats).toJson()) < 0 || !f.commit()) log(QStringLiteral("could not save the scores"));
}

void LostOnLogosBackend::publishPacks() {
  QJsonArray out;
  const QDir dir(dataDir() + QStringLiteral("/packs"));
  for (const QString &id : dir.entryList(QDir::Dirs | QDir::NoDotAndDotDot, QDir::Name)) {
    if (id.contains('.')) continue; // half-built
    const QJsonObject p = readJson(dir.filePath(id) + QStringLiteral("/pack.json"));
    if (p.value("format").toInt() != 1) continue;
    const QJsonObject s = m_stats.value("packs").toObject().value(id).toObject();
    const QJsonObject ps = m_stats.value("packs").toObject().value(id + QStringLiteral("+photos")).toObject();
    const QJsonArray here = photosHere(id), listed = photosFor(id, p);
    out.append(QJsonObject{{"photos", here.size()}, {"photosToGet", here.isEmpty() ? listed.size() : 0}, {"photosSize", bytesOf(listed)},
                           {"photoBest", ps.value("best").toInt()}, {"photoToday", ps.value("daily").toObject().value(today()).toInt(-1)},
                           {"id", id}, {"name", p.value("name")}, {"version", p.value("version")}, {"source", p.value("source")},
                           {"spots", p.value("spots").toArray().size()}, {"best", s.value("best").toInt()}, {"games", s.value("games").toInt()},
                           {"today", s.value("daily").toObject().value(today()).toInt(-1)}});
  }
  setPacksJson(compact(out));
}

QString LostOnLogosBackend::removePack(QString id) {
  if (id.isEmpty() || id != idFor(id)) return QStringLiteral("Unknown map."); // never a path
  if (m_job.active && (idFor(m_job.region) == id || m_photos.id == id)) return QStringLiteral("This map is being prepared.");
  if (!QDir(packDir(id)).removeRecursively()) return QStringLiteral("Could not remove the map.");
  QDir(photoDir(id)).removeRecursively();
  if (m_game.id == id) m_game = Game();
  publishPacks();
  publishRegions();
  return {};
}

// ── Playing ─────────────────────────────────────────────────────────────────

QString LostOnLogosBackend::startGame(QString id, bool daily, bool photos) {
  if (id.isEmpty() || id != idFor(id)) return error(QStringLiteral("Unknown map."));
  const QJsonObject pack = readJson(packDir(id) + QStringLiteral("/pack.json"));
  const QJsonArray spots = photos ? photosHere(id) : pack.value("spots").toArray();
  if (pack.value("format").toInt() != 1 || spots.isEmpty())
    return error(photos ? QStringLiteral("There are no photos for this map yet.") : QStringLiteral("This map is damaged. Remove it and get it again."));
  Game g;
  g.id = id, g.name = pack.value("name").toString(), g.today = today(), g.daily = daily, g.photos = photos;
  g.diagonal = pack.value("diagonal").toDouble();
  // The daily game: same map version, same day, same places for everybody.
  const quint64 seed = daily ? lol::seedFrom((pack.value("region").toString() + '|' + (photos ? QStringLiteral("photos") : pack.value("version").toString()) + '|' + g.today).toStdString())
                             : QRandomGenerator::system()->generate64();
  g.spots = lol::pickSpots(seed, int(spots.size()));
  const QJsonObject map = pack.value("map").toObject();
  const QJsonArray places = map.value("places").toArray();
  for (int s : g.spots) {
    QJsonObject t = spots.at(s).toObject();
    if (photos) { // photos come without a place name: the closest on the map
      double best = 1e12;
      for (const auto &v : places) {
        const QJsonArray at = v.toObject().value("at").toArray();
        const double d = lol::distanceM(t.value("lat").toDouble(), t.value("lon").toDouble(), at.at(1).toDouble() / 1e5, at.at(0).toDouble() / 1e5);
        if (d < best) best = d, t.insert("near", v.toObject().value("n"));
      }
      if (!t.contains("near")) t.insert("near", g.name);
    }
    g.truth.append(t);
  }
  m_game = g;
  // The coloured land behind the map; a map from a file has none.
  const QString outlines = qEnvironmentVariable("LOST_ON_LOGOS_OUTLINES", QStringLiteral(":/outlines"));
  const QJsonObject outline = readJson(outlines + '/' + id + QStringLiteral(".json"));
  const QJsonValue world = outline.isEmpty() ? QJsonValue() : readJson(outlines + QStringLiteral("/world.json")).value("land");
  return compact(QJsonObject{{"land", outline.value("land")}, {"around", outline.value("around")}, {"world", world}, {"name", g.name}, {"daily", daily}, {"photos", photos}, {"rounds", int(g.spots.size())}, {"box", map.value("box")},
                             {"lines", map.value("lines")}, {"places", map.value("places")}});
}

QString LostOnLogosBackend::currentRound() {
  if (m_game.round >= m_game.spots.size()) return error(QStringLiteral("No game is running."));
  QJsonObject r{{"round", int(m_game.round) + 1}, {"rounds", int(m_game.spots.size())}, {"total", m_game.total}};
  if (m_game.photos) {
    // Only the pixels and the compass: who took it, and where, come with the
    // answer. (Saving it again dropped the position in the file itself.)
    const QJsonObject t = m_game.truth.at(int(m_game.round)).toObject();
    QFile f(photoDir(m_game.id) + '/' + t.value("id").toString() + QStringLiteral(".jpg"));
    if (!f.open(QIODevice::ReadOnly)) return error(QStringLiteral("A photo is missing. Remove this map and get it again."));
    r.insert("photo", QJsonObject{{"image", QString(QStringLiteral("data:image/jpeg;base64,") + QString::fromLatin1(f.readAll().toBase64()))}, {"az", t.value("az")}});
    return compact(r);
  }
  const QJsonObject scene = readJson(packDir(m_game.id) + QStringLiteral("/spot-%1.json").arg(m_game.spots[m_game.round]));
  if (scene.isEmpty()) return error(QStringLiteral("This map is damaged. Remove it and get it again."));
  r.insert("scene", scene);
  return compact(r);
}

QString LostOnLogosBackend::guess(double lat, double lon) {
  if (m_game.round >= m_game.spots.size()) return error(QStringLiteral("No game is running."));
  if (m_game.guessed) return error(QStringLiteral("This round already has its guess."));
  if (!std::isfinite(lat) || !std::isfinite(lon) || std::abs(lat) > 90 || std::abs(lon) > 360) return error(QStringLiteral("That is not a place."));
  const QJsonObject t = m_game.truth.at(int(m_game.round)).toObject();
  const double d = lol::distanceM(lat, lon, t.value("lat").toDouble(), t.value("lon").toDouble());
  const int score = lol::scoreFor(d, m_game.diagonal);
  m_game.guessed = true;
  m_game.total += score;
  const bool last = m_game.round + 1 == m_game.spots.size();
  QJsonObject r{{"lat", t.value("lat")}, {"lon", t.value("lon")}, {"guessLat", lat}, {"guessLon", lon}, {"distance", std::round(d)},
                {"score", score}, {"total", m_game.total}, {"near", t.value("near")}, {"last", last}};
  if (m_game.photos) {
    r.insert("credit", QJsonObject{{"by", t.value("by")}, {"licence", t.value("licence")}, {"from", t.value("from")}, {"day", t.value("day")}});
  }
  m_game.results.append(r);
  if (last) {
    QJsonObject packs = m_stats.value("packs").toObject(), s = packs.value(m_game.scores()).toObject(), days = s.value("daily").toObject();
    const int best = s.value("best").toInt();
    r.insert("record", m_game.total > best);
    s.insert("best", std::max(best, m_game.total));
    s.insert("games", s.value("games").toInt() + 1);
    if (m_game.daily && !days.contains(m_game.today)) { // the first try counts
      days.insert(m_game.today, m_game.total);
      while (days.size() > 60) days.erase(days.begin()); // oldest first
      s.insert("daily", days);
    }
    packs.insert(m_game.scores(), s);
    m_stats.insert("packs", packs);
    saveStats();
    publishPacks();
    r.insert("best", s.value("best"));
    r.insert("results", m_game.results);
  }
  return compact(r);
}

QString LostOnLogosBackend::nextRound() {
  if (!m_game.guessed) return QStringLiteral("Guess first.");
  m_game.guessed = false;
  ++m_game.round;
  return {};
}
