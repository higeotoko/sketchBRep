// docs/lanes/energy4.md (A3-2 段3): see EnergyWebClient.h.
#include "EnergyWebClient.h"

#include <QElapsedTimer>
#include <QEventLoop>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QTimer>
#include <QUrl>

namespace sbr::app {

namespace {
EnergyWebTransport& transport() {
  static EnergyWebTransport t;
  return t;
}
bool inFlight = false;
QElapsedTimer sinceLast;  // since the last request over the network ended
constexpr qint64 kPauseMs = 10000;
}  // namespace

void setEnergyWebTransport(EnergyWebTransport t) { transport() = std::move(t); }

QString energyWebUrl() {
  const QByteArray given = qgetenv("SBR_ENERGY_API_URL");
  if (!given.isEmpty()) return QString::fromLocal8Bit(given);
  return QString::fromUtf8(doc::kEnvelopeEvalUrl);
}

QString energyHouseUrl() {
  const QByteArray given = qgetenv("SBR_ENERGY_HOUSE_API_URL");
  if (!given.isEmpty()) return QString::fromLocal8Bit(given);
  return QString::fromUtf8(doc::kHouseEvalUrl);
}

QString energyWebBusyReason() {
  if (inFlight) return QObject::tr("前の計算の答えを待っています（1 回ずつ送ります）");
  if (!transport() && sinceLast.isValid() && sinceLast.elapsed() < kPauseMs)
    return QObject::tr("前に送ってから %1 秒たっていません（続けて送らない決まりです。少し待ってから）")
        .arg(kPauseMs / 1000);
  return {};
}

EnergyWebReply postEnergyWeb(const std::string& url, const std::string& body, int timeoutMs) {
  EnergyWebReply out;
  if (inFlight) {
    out.networkError = "前の計算の答えを待っています";
    return out;
  }
  inFlight = true;
  if (transport()) {
    out = transport()(url, body);
    inFlight = false;
    return out;
  }
  QNetworkAccessManager network;
  QNetworkRequest request{QUrl(QString::fromStdString(url))};
  request.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/xml; charset=utf-8"));
  request.setHeader(QNetworkRequest::UserAgentHeader, QStringLiteral("SketchBRep"));
  QNetworkReply* reply = network.post(request, QByteArray::fromStdString(body));
  QEventLoop loop;
  QTimer timeout;
  timeout.setSingleShot(true);
  bool timedOut = false;
  QObject::connect(&timeout, &QTimer::timeout, reply, [reply, &timedOut] {
    timedOut = true;
    reply->abort();
  });
  QObject::connect(reply, &QNetworkReply::finished, &loop, &QEventLoop::quit);
  timeout.start(timeoutMs);
  loop.exec();
  out.status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
  out.body = reply->readAll().toStdString();
  if (out.status == 0) {
    out.networkError = timedOut ? QObject::tr("%1 秒たっても答えが無い").arg(timeoutMs / 1000).toStdString()
                                : reply->errorString().toStdString();
  }
  reply->deleteLater();
  inFlight = false;
  sinceLast.start();
  return out;
}

}  // namespace sbr::app
