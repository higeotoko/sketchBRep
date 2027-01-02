#pragma once

// docs/lanes/energy4.md (A3-2 段3): the one place that talks to the national web program's API. It sends only when
// asked (a person's button after the preview, or the AI with 'confirm': true), one request at a time, and never again
// by itself (the API's terms forbid running it continuously). Tests replace the network with setEnergyWebTransport, so
// nothing leaves the PC in the tests and CI.

#include <functional>
#include <string>

#include <QString>

#include "sbr/doc/EnergyHouse.h"
#include "sbr/doc/EnergyWeb.h"

namespace sbr::app {

struct EnergyWebReply {
  int status = 0;            // HTTP status; 0: nothing came back
  std::string body;
  std::string networkError;  // the transport's words when nothing came back
};
using EnergyWebTransport = std::function<EnergyWebReply(const std::string& url, const std::string& body)>;

// Tests: answers in place of the network (nothing is sent). An empty function puts the network back.
void setEnergyWebTransport(EnergyWebTransport transport);
// The API's address: SBR_ENERGY_API_URL when set (a local stand-in), else doc::kEnvelopeEvalUrl.
QString energyWebUrl();
// docs/lanes/energy5.md: the 一次エネ (住宅版) API: SBR_ENERGY_HOUSE_API_URL when set, else doc::kHouseEvalUrl.
QString energyHouseUrl();
// Why a send cannot start now ("" it can): one is on its way, or the last one ended a short while ago (the network
// only; the tests' stand-in has no pause).
QString energyWebBusyReason();
// One POST of the XML (Content-Type: application/xml; charset=utf-8), waiting up to timeoutMs.
EnergyWebReply postEnergyWeb(const std::string& url, const std::string& body, int timeoutMs = 60000);

// What one send did.
struct EnergyWebSend {
  bool sent = false;  // the request went out (the answer may still be an error)
  doc::EnvelopeXml xml;
  doc::EnvelopeWebResult result;
  std::string url;
  std::string message;  // people's words: why it did not go, or the error
};

// docs/lanes/energy5.md: what one send of the 一次エネ (住宅版) did.
struct HouseWebSend {
  bool sent = false;
  doc::HouseXml xml;
  doc::HouseWebResult result;
  std::string url;
  std::string message;
};

}  // namespace sbr::app
