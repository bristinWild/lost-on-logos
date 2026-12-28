#pragma once

#include <atomic>
#include <functional>
#include <thread>
#include <vector>

#include <QJsonArray>
#include <QJsonObject>
#include <QThreadPool>
#include <QString>

#include "logos_ui_plugin_context.h"
#include "rep_lost_on_logos_source.h"

class QNetworkAccessManager;
class QTimer;

/**
 * @brief Backend of Lost on Logos: maps in, games out.
 *
 * Maps come from the `osm` module (github.com/aegonmyy/logos-osm): it knows the
 * regions, reads the on-chain registry, downloads a map from Logos Storage and
 * verifies its checksum. Street photos are optional and come from Panoramax
 * (panoramax.fr), an open, federated photo commons. The engine (lib/lol_core) then turns the map into a
 * game pack once, on a worker thread; games are played from the pack, offline.
 *
 * The current game lives here, not in the view, so the view never holds an
 * answer before the guess.
 */
class LostOnLogosBackend : public LostOnLogosSimpleSource, public LogosUiPluginContext {
public:
  LostOnLogosBackend();
  ~LostOnLogosBackend() override;

  QString refreshRegions() override;
  QString getRegion(QString path) override;
  QString importFile(QString file, QString name) override;
  QString cancelJob() override;
  QString removePack(QString id) override;
  QString getPhotos(QString id) override;
  QString startGame(QString id, bool daily, bool photos) override;
  QString currentRound() override;
  QString guess(double lat, double lon) override;
  QString nextRound() override;

protected:
  void onContextReady() override;

private:
  // One call into the osm module. `done` gets its "result", or an error.
  using OsmDone = std::function<void(const QJsonObject &result, const QString &error)>;
  void osm(const QString &op, QJsonObject args, OsmDone done, const char *session = nullptr);

  void withSession(std::function<void(const QString &error)> then, bool direct = false);
  void loadStatuses(int from);
  void loadSizes();
  void publishRegions();
  void publishPacks();

  struct Job {
    bool active = false;
    int serial = 0; // replies for an older job are ignored
    QString region, name, version, source, osmJob, file;
    bool ownFile = false; // downloaded by us: delete after building
    int misses = 0, waits = 0;
    double mapBytes = 0, photoBytes = 0, shown = 0;
    int retries = 0;      // of the direct download
    QString md5;          // what the direct download must match
    bool direct = false;  // second attempt, straight from Geofabrik
    bool refused = false; // a Geofabrik server turned us away
  };
  void beginJob(const QString &region, const QString &name);
  enum Part { Find, Map, Build, Photo };
  void setStep(Part part, const QString &step, double done = 0, const QString &detail = {});
  void failJob(const QString &message);
  void lookUp();
  void askStorage(const QString &cid, const QString &md5);
  void fetch(const QString &cid, const QString &md5);
  void fetchDirect(const QString &why);
  void readChecksum(const QString &url, int attempt, const QString &ipv4 = {}, int hops = 0);
  void pollFetch();
  void build();
  void finishBuild(const QString &error, bool cancelled);

  // Photos: which exist (src/photos, chosen by scripts/photo-index.py), which
  // are here, and fetching the rest.
  QJsonArray photosFor(const QString &id, const QJsonObject &pack) const;
  QJsonArray photosHere(const QString &id) const;
  void startPhotos(const QString &id, const QJsonArray &photos);
  void nextPhoto();
  void keepPhoto(const QJsonObject &photo, const QByteArray &bytes);

  QString dataDir() const;
  QString packDir(const QString &id) const;
  QString photoDir(const QString &id) const;
  QJsonObject readJson(const QString &file) const;
  void saveStats();

  QJsonArray m_regions;
  bool m_sessionOpen = false, m_directOpen = false, m_loadingRegions = false;
  Job m_job;
  QTimer *m_poll = nullptr;
  QNetworkAccessManager *m_net = nullptr;
  std::thread m_builder;
  std::atomic<bool> m_cancel{false};
  QThreadPool m_photoWorkers;
  struct Photos {
    QString id;
    QJsonArray todo, done;
    int all = 0, failed = 0, attempt = 0;
  } m_photos;

  QJsonObject m_stats; // {packs: {id: {best, games, daily: {date: score}}}}

  struct Game {
    QString id, name, today;
    bool daily = false, photos = false, guessed = false;
    QString scores() const { return photos ? id + QStringLiteral("+photos") : id; }
    double diagonal = 0;
    std::vector<int> spots;
    size_t round = 0;
    int total = 0;
    QJsonArray truth, results;
  } m_game;
};
