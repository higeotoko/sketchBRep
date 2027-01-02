#include "sbr/api/McpServer.h"

#include <cctype>
#include <cstdlib>
#include <fstream>
#include <regex>
#include <filesystem>
#include <iterator>

#ifdef _WIN32
#include <windows.h>
#else
#include <pwd.h>
#include <unistd.h>
#endif

#include <nlohmann/json.hpp>

#include "sbr/InputGuard.h"

namespace sbr::api {
namespace {

using json = nlohmann::json;

const char* const kProtocolVersions[] = {"2025-06-18", "2025-03-26", "2024-11-05"};

json rpcResult(const json& id, json result) {
  return json{{"jsonrpc", "2.0"}, {"id", id}, {"result", std::move(result)}};
}

json rpcError(const json& id, int code, const std::string& message) {
  return json{{"jsonrpc", "2.0"}, {"id", id}, {"error", {{"code", code}, {"message", message}}}};
}

std::string base64(const std::string& bytes) {
  static const char* table = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
  std::string out;
  out.reserve((bytes.size() + 2) / 3 * 4);
  std::size_t i = 0;
  for (; i + 2 < bytes.size(); i += 3) {
    const unsigned v = (static_cast<unsigned char>(bytes[i]) << 16) |
                       (static_cast<unsigned char>(bytes[i + 1]) << 8) | static_cast<unsigned char>(bytes[i + 2]);
    out += table[(v >> 18) & 63];
    out += table[(v >> 12) & 63];
    out += table[(v >> 6) & 63];
    out += table[v & 63];
  }
  if (i < bytes.size()) {
    unsigned v = static_cast<unsigned char>(bytes[i]) << 16;
    if (i + 1 < bytes.size()) v |= static_cast<unsigned char>(bytes[i + 1]) << 8;
    out += table[(v >> 18) & 63];
    out += table[(v >> 12) & 63];
    out += i + 1 < bytes.size() ? table[(v >> 6) & 63] : '=';
    out += '=';
  }
  return out;
}

// Lane mcpwalk1: SBR_MCP_SHORT_TOOLS=1: tools/list with the beginning of each description only (the whole list is 500 KB,
// more than some clients can hold beside the work); find_commands {names} gives a description whole.
std::string shortDescription(std::string whole) {
  // Where a command came from ("docs/lanes/loads.md: ", "Lane wall1 (M-5): ") says nothing to a client.
  static const std::regex origin("^(docs/|[Ll]ane )[^:.]{0,60}(\\.md)?[^:]{0,40}: ");
  whole = std::regex_replace(whole, origin, "", std::regex_constants::format_first_only);
  std::size_t most = 240;
  if (whole.size() <= most + 60) return whole;
  while (most > 0 && (static_cast<unsigned char>(whole[most]) & 0xC0) == 0x80) --most;
  return whole.substr(0, most) + "… (whole: find_commands {names})";
}

// tools/call result. A command result carrying "image_path" (capture_view)
// also returns the picture itself so the model can look at the view.
json toolResult(const json& response) {
  if (!response.value("ok", false)) {
    json said = json::array({{{"type", "text"}, {"text", response.value("error", std::string("failed"))}}});
    // Lane mcpaudit2: an argument passed over is most often why it failed, and the refusal did not say it.
    if (response.contains("notes") && response["notes"].is_array())
      for (const json& note : response["notes"])
        if (note.is_string()) said.push_back({{"type", "text"}, {"text", "note: " + note.get<std::string>()}});
    return json{{"content", said}, {"isError", true}};
  }
  const json result = response.value("result", json::object());
  json content = json::array({{{"type", "text"}, {"text", result.dump()}}});
  // Lane mcpwalk1: what is said beside the answer (an argument passed over, a short form of a long answer) is a text of its own.
  if (response.contains("notes") && response["notes"].is_array())
    for (const json& note : response["notes"])
      if (note.is_string()) content.push_back({{"type", "text"}, {"text", "note: " + note.get<std::string>()}});
  if (result.is_object() && result.contains("image_path") && result["image_path"].is_string()) {
    std::ifstream in(std::filesystem::u8path(result["image_path"].get<std::string>()), std::ios::binary);
    const std::string bytes((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    if (!bytes.empty()) content.push_back({{"type", "image"}, {"data", base64(bytes)}, {"mimeType", "image/png"}});
  }
  return json{{"content", content}, {"isError", false}};
}

}  // namespace

const char* McpServer::instructions() {
  return "SketchBRep is an architectural B-rep modeler. Units are millimetres, angles degrees, Z is up. "
         "Every tool call is validated like a GUI edit: on failure nothing changes. "
         "To make a timber house from the site to its 申請図 / 実施図, first read get_construction_guide {system: \"timber\", "
         "section: \"work_order\"} (the order and the commands of each step) and ask permit_checks {} what is left; "
         "with walls drawn already and the frame to put in, section \"walls_to_frame\" is the shortest way (generate_frame, "
         "generate_foundation, loads, layout_bearing_walls); "
         "find_commands {query} finds a command by words, {names} describes it whole. Long answers have 'brief': true. Workflow: "
         "list_objects {brief: true} / query_objects / get_object to inspect (get_object lists numbered faces with normals), create "
         "profiles (create_rectangle, create_circle, create_polygon) or create_box, then extrude / push_pull "
         "(select faces by index or {\"normal\": [x,y,z]}). Dimensions stay editable through set_parameter "
         "(keys from get_object.parameters). Use batch for multi-step edits: it is one undo step and is "
         "reverted as a whole if a step fails; \"$1.id\" refers to step 1's result; steps in it need no preview call, "
         "and 'brief': true keeps its answer short, so a whole house can be made in a few batches. Prefer editing "
         "parameters over rebuilding geometry. Points need not be computed: wherever a point is asked for, name "
         "it by the model instead of [x, y, z]: {\"id\", \"corner\": \"min\"|\"max\"|\"center\" or [x, y, z] of those} "
         "(bounds), {\"id\", \"vertex\": n} / {\"id\", \"edge\": n, \"at\": \"start\"|\"mid\"|\"end\" or \"t\": 0..1} / "
         "{\"id\", \"face\": n} (numbers from get_object.corners / edges / faces), {\"grid\": \"X1/Y2\"} or "
         "{\"from\": point, \"to\": point, \"t\": 0.5}, each with optional \"level\": \"2FL\", \"z\", \"offset\": [dx, dy, dz]; "
         "vectors and directions also take {\"from\": point, \"to\": point} or {\"id\", \"edge\"}. move, copy_array "
         "and move_vertices take 'from' and 'to' instead of a vector (that point lands on this one); rotate takes "
         "from_direction / to_direction instead of an angle. Check results with measure (distances, gaps, "
         "angles) rather than screenshots. After timber edits use check_frame: missing information is not_evaluated, never a safety approval. Before structural modeling read get_construction_guide {system} "
         "and choose dimensions from list_sections {system, role}, rather than general knowledge.";
}

// Lane robust1: whatever a client sends is answered, never the end of the program (and of the work open in it).
std::string tooLongRequest() {
  return rpcError(nullptr, -32600, "invalid request: a message is at most " + std::to_string(kMostRequestBytes >> 20) + " MB").dump();
}

std::optional<std::string> McpServer::handle(const std::string& message) {
  if (!jsonNestingWithin(message, kMostCommandNesting)) return rpcError(nullptr, -32600, "invalid request: nested too deep").dump();
  try {
    return answer(message);
  } catch (const std::exception& e) {
    const json request = json::parse(message, nullptr, false);
    const json id = request.is_object() && request.contains("id") ? request["id"] : json();
    return rpcError(id, -32602, std::string("invalid request: ") + e.what()).dump(-1, ' ', false, json::error_handler_t::replace);
  }
}

std::optional<std::string> McpServer::answer(const std::string& message) {
  json request;
  try {
    request = json::parse(message);
  } catch (const json::exception&) {
    return rpcError(nullptr, -32700, "parse error").dump();
  }
  if (!request.is_object()) return rpcError(nullptr, -32600, "invalid request").dump();
  const json id = request.value("id", json());
  const std::string method = request.value("method", std::string());
  const bool notification = !request.contains("id");
  const json params = request.value("params", json::object());

  if (notification) return std::nullopt;  // notifications/initialized, cancelled, ...

  if (method == "initialize") {
    std::string version = kProtocolVersions[0];
    const std::string wanted = params.value("protocolVersion", std::string());
    for (const char* v : kProtocolVersions) {
      if (wanted == v) version = v;
    }
    return rpcResult(id, {{"protocolVersion", version},
                          {"capabilities", {{"tools", json::object()}, {"resources", json::object()}}},
                          {"serverInfo", {{"name", serverName_}, {"version", "0.1.0"}}},
                          {"instructions", instructions()}})
        .dump();
  }
  if (method == "ping") return rpcResult(id, json::object()).dump();
  if (method == "tools/list") {
    const json described = json::parse(backend_(R"({"command": "describe"})"), nullptr, false);
    if (described.is_discarded() || !described.value("ok", false)) {
      const std::string why = described.is_discarded() ? "backend unavailable"
                                                       : described.value("error", std::string("backend error"));
      return rpcError(id, -32603, why).dump();
    }
    json tools = json::array();
    const char* asked = std::getenv("SBR_MCP_SHORT_TOOLS");
    const bool shortTools = asked && *asked && std::string(asked) != "0";
    for (const json& t : described["result"]) {
      json tool = {{"name", t["name"]}, {"description", t["description"]}, {"inputSchema", t["input_schema"]}};
      // docs/lanes/mcp-thick.md: which command reads back what this one writes.
      if (shortTools) {
        tool["description"] = shortDescription(t["description"].get<std::string>());
      } else if (t.contains("read_back") && t["read_back"].is_string() && t["description"].is_string())
        tool["description"] = t["description"].get<std::string>() + " Read back with " +
                              t["read_back"].get<std::string>() + ".";
      // MCP tool annotations: clients may run read-only tools without asking.
      const auto effect=t.value("effect",std::string());
      tool["annotations"]={{"readOnlyHint",effect=="read"},
                           {"destructiveHint",effect!="read"&&effect!="view_write"},
                           {"openWorldHint",effect=="external_io"}};
      tools.push_back(std::move(tool));
    }
    return rpcResult(id, {{"tools", tools}}).dump();
  }
  if (method == "resources/list") {
    return rpcResult(id, {{"resources", json::array({{{"uri", "sketchbrep://construction/timber"},
                         {"name", "木造の手引き"}, {"mimeType", "text/markdown"},
                         {"description", "Project construction guide from embedded tables and overrides"}}})}}).dump();
  }
  if (method == "resources/read") {
    const std::string uri = params.value("uri", std::string());
    if (uri != "sketchbrep://construction/timber") return rpcError(id, -32602, "unknown resource: " + uri).dump();
    const json response = json::parse(backend_(R"({"command":"get_construction_guide","args":{"system":"timber"}})"), nullptr, false);
    if (!response.is_object() || !response.value("ok", false)) return rpcError(id, -32603, "construction guide unavailable").dump();
    return rpcResult(id, {{"contents", json::array({{{"uri", uri}, {"mimeType", "text/markdown"},
                         {"text", response.at("result").at("markdown")}}})}}).dump();
  }
  if (method == "tools/call") {
    const std::string name = params.value("name", std::string());
    if (name.empty()) return rpcError(id, -32602, "missing tool name").dump();
    const json call = {{"command", name}, {"args", params.value("arguments", json::object())}};
    json response = json::parse(backend_(call.dump()), nullptr, false);
    if (response.is_discarded()) response = json{{"ok", false}, {"error", "backend returned invalid JSON"}};
    return rpcResult(id, toolResult(response)).dump();
  }
  return rpcError(id, -32601, "method not found: " + method).dump();
}

std::string bridgeServerName() {
  // docs/204: a name of its own (the GUI tests set one per run), so that a test never reaches the
  // app a person has open with AI access on: on Windows a second server of the same pipe name is
  // allowed, and a client may be connected to either.
  if (const char* own = std::getenv("SBR_AI_BRIDGE_NAME"); own && *own) return own;
  // MCP clients may start sbr_mcp with a reduced environment, so ask the OS
  // for the account name where possible.
#ifdef _WIN32
  char account[257] = {};
  DWORD size = sizeof(account);
  const char* user = GetUserNameA(account, &size) ? account : std::getenv("USERNAME");
#else
  const passwd* pw = getpwuid(getuid());
  const char* user = pw ? pw->pw_name : std::getenv("USER");
#endif
  std::string name = "sketchbrep-ai";
  if (user && *user) {
    name += '-';
    for (const char* c = user; *c; ++c) {
      const unsigned char u = static_cast<unsigned char>(*c);
      name += std::isalnum(u) ? static_cast<char>(u) : '_';
    }
  }
  return name;
}

}  // namespace sbr::api
