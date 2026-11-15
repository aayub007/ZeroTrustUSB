// ZeroTrustUSB: developed with ChatGPT assistance.
// Included inside the power-chain namespace; HTTP owns NVS, not SPI/I2C.
WebServer server(80);
String quote(const String &s) {
  String out = "\"";
  for (size_t i = 0; i < s.length(); ++i) {
    const uint8_t c = s[i];
    if (c == '"' || c == '\\') { out += '\\'; out += char(c); }
    else if (c < 32) { char b[7]; snprintf(b, sizeof(b), "\\u%04x", c); out += b; }
    else out += char(c);
  }
  return out + "\"";
}
struct Event { uint32_t id=0, ms=0; String kind,message; };
Event events[32]; size_t eventHead=0,eventSize=0; uint32_t eventSequence=0;
void logEvent(const char *kind,const String &message) { auto &e=events[eventHead];e.id=++eventSequence;e.ms=millis();e.kind=kind;e.message=message;eventHead=(eventHead+1)%32; if(eventSize<32) ++eventSize; }
constexpr size_t MAX_CARDS=32;
struct RegisteredCard {
  byte length = 0, uid[10] = {};
  char name[61] = {};
  bool admin = false, enabled = true;
};
struct CardRegistry {
  uint32_t magic = 0x5A545501;
  uint32_t count = 0;
  RegisteredCard cards[MAX_CARDS];
};
static_assert(sizeof(RegisteredCard)==74 && sizeof(CardRegistry)==2376,"Preserve saved RFID NVS layout");
CardRegistry registry;
// Registry I/O runs only on the main loop. Reuse one bounded buffer instead of
// placing full registries/blobs in nested frames on Arduino's 8 KB loop stack.
static uint8_t registryIoBuffer[sizeof(uint32_t)+sizeof(RegisteredCard)*MAX_CARDS];
void resetRegistry(CardRegistry &value) {
  value.magic=0x5A545501; value.count=0;
  for(auto &card:value.cards) card=RegisteredCard();
}
bool registryWritable = false;
uint32_t registryRevision = 1;
String recognizedName;
bool validUidLength(size_t length) { return length == 4 || length == 7 || length == 10; }
bool parseUid(const String &text, RegisteredCard &card) {
  if (text.length() > 64) return false;
  String digits;
  for (size_t i = 0; i < text.length(); ++i) {
    const char c = text[i];
    if (isxdigit((unsigned char)c)) digits += c;
    else if (c != ' ' && c != ':' && c != '-' && c != '\t') return false;
  }
  if (digits.length() % 2 || !validUidLength(digits.length() / 2)) return false;
  card.length = digits.length() / 2;
  for (byte i = 0; i < card.length; ++i) card.uid[i] = strtoul(digits.substring(i * 2, i * 2 + 2).c_str(), nullptr, 16);
  return true;
}
bool validCardName(const String &name) {
  if (name.isEmpty() || name.length() > 60) return false;
  for (size_t i = 0; i < name.length(); ++i) if ((uint8_t)name[i] < 32 || (uint8_t)name[i] == 127) return false;
  return true;
}
// Separate role blobs, double-buffered; active is the single NVS commit point.
// Legacy combined registry remains untouched for migration/provenance.
bool saveRegistry(const CardRegistry &value) {
  Preferences p; if(!p.begin("ztusb-rfid",false)) return false;
  const uint8_t active=p.getUChar("active",0xff), slot=active==0xa0?1:0;
  auto &blob=registryIoBuffer;
  memset(blob,0,sizeof(blob));
  bool saved=true;
  for(unsigned role=0;role<2 && saved;++role) {
    unsigned count=0;
    for(unsigned i=0;i<value.count;++i) if(value.cards[i].admin==(role==0)) {
      memcpy(blob+4+count*sizeof(RegisteredCard),&value.cards[i],sizeof(RegisteredCard)); ++count;
    }
    memcpy(blob,&count,4);
    const String key=String(role?"e":"a")+String(slot);
    const size_t length=4+count*sizeof(RegisteredCard);
    saved=p.putBytes(key.c_str(),blob,length)==length;
  }
  saved=saved && p.putUChar("active",0xa0|slot)==1;
  p.end(); return saved;
}
bool readRoleRegistry(Preferences &p,CardRegistry &out) {
  const uint8_t active=p.getUChar("active",0xff);
  if(active!=0xa0 && active!=0xa1) return false;
  resetRegistry(out);
  for(unsigned role=0;role<2;++role) {
    const String key=String(role?"e":"a")+String(active&1);
    const size_t len=p.getBytesLength(key.c_str());
    auto &blob=registryIoBuffer;
    if(len<4 || len>sizeof(blob) || p.getBytes(key.c_str(),blob,len)!=len) return false;
    unsigned count; memcpy(&count,blob,4);
    if(count>MAX_CARDS || len!=4+count*sizeof(RegisteredCard) || out.count+count>MAX_CARDS) return false;
    for(unsigned i=0;i<count;++i) {
      memcpy(&out.cards[out.count],blob+4+i*sizeof(RegisteredCard),sizeof(RegisteredCard));
      out.cards[out.count++].admin=role==0;
    }
  }
  return true;
}

void loadRegistry() {
  Preferences preferences;
  if (!preferences.begin("ztusb-rfid", false)) {
    logEvent("registry", "Registry storage unavailable; no cards recognized."); return;
  }
  const bool roleStored=preferences.isKey("active");
  const size_t length = roleStored?sizeof(registry):preferences.isKey("registry")?preferences.getBytesLength("registry"):0;
  bool valid = roleStored?readRoleRegistry(preferences,registry):
    length == sizeof(registry) && preferences.getBytes("registry", &registry, sizeof(registry)) == sizeof(registry);
  preferences.end();
  if (length == 0) {
    resetRegistry(registry);registryWritable=true;
    logEvent("registry","No saved roles. Explicit dashboard first-admin setup required; scans never enroll cards.");return;
  }
  valid = valid && registry.magic == 0x5A545501 && registry.count <= MAX_CARDS;
  for (size_t i = 0; valid && i < registry.count; ++i) {
    const auto &c = registry.cards[i];
    valid = validUidLength(c.length) && memchr(c.name, '\0', sizeof(c.name)) && validCardName(c.name);
    for (size_t j = 0; valid && j < i; ++j) {
      const auto &other = registry.cards[j];
      if (c.length == other.length && memcmp(c.uid, other.uid, c.length) == 0) valid = false;
    }
  }
  if (!valid) { resetRegistry(registry); logEvent("registry", "Invalid stored registry; recognition and editing disabled."); return; }
  registryWritable = true; // Legacy blob is read-only until an explicit management commit.
  logEvent("registry", "Loaded " + String(registry.count) + " saved cards from NVS.");
}

struct CardManagement {
  bool pending=false,first=false;uint32_t expires=0,revision=0,scan=0;
  CardRegistry next;RegisteredCard target;String operation,uid,result="No management action pending";
} cardManagement;
uint32_t scanSequence=0;
String uidText(const byte *uid,byte length) {
  String text;for(byte i=0;i<length;++i) { if(i) text+=' ';char b[3];snprintf(b,3,"%02X",uid[i]);text+=b; }return text;
}
bool matches(const RegisteredCard &c,const byte *uid,byte length) { return c.length==length && !memcmp(c.uid,uid,length); }
int findCard(const byte *uid,byte length) { for(unsigned i=0;i<registry.count;++i) if(matches(registry.cards[i],uid,length)) return i;return -1; }
unsigned adminCount() { unsigned n=0;for(unsigned i=0;i<registry.count;++i) if(registry.cards[i].enabled && registry.cards[i].admin) ++n;return n; }
constexpr uint32_t SESSION_LIFETIME_MS = 8UL * 60UL * 60UL * 1000UL;
struct LoginSession { String token; uint32_t started = 0; bool admin = false; };
LoginSession sessions[4];
unsigned int loginFailures = 0;
uint32_t lastLoginFailure = 0;
void securityHeaders() {
  server.sendHeader("X-Content-Type-Options", "nosniff");
  server.sendHeader("X-Frame-Options", "DENY");
  server.sendHeader("Referrer-Policy", "no-referrer");
  server.sendHeader("Permissions-Policy", "camera=(), microphone=(), geolocation=()");
}
void jsonResponse(int status, const String &body) {
  securityHeaders();
  server.sendHeader("Cache-Control", "no-store"); server.send(status, "application/json", body);
}
bool sameOriginRequest() {
  const String origin = server.header("Origin");
  return server.header("Sec-Fetch-Site") != "cross-site" &&
         (origin.isEmpty() || origin == "http://192.168.4.1") &&
         (server.method() != HTTP_POST || server.header("X-ZeroTrustUSB-Request") == "dashboard");
}
LoginSession *currentSession() {
  const String cookies = server.header("Cookie");
  int start = 0;
  while (start < (int)cookies.length()) {
    int end = cookies.indexOf(';', start); if (end < 0) end = cookies.length();
    String cookie = cookies.substring(start, end); cookie.trim();
    if (cookie.startsWith("ztusb_session=")) {
      const String token = cookie.substring(14);
      for (auto &s : sessions) {
        if (!s.token.isEmpty() && s.token == token) {
          if (millis() - s.started < SESSION_LIFETIME_MS) return &s;
          s.token = ""; s.admin = false;
        }
      }
    }
    start = end + 1;
  }
  return nullptr;
}
bool requireAdmin() {
  if (!sameOriginRequest()) { jsonResponse(403, "{\"error\":\"Origin rejected\"}"); return false; }
  auto *s = currentSession();
  if (!s) { jsonResponse(401, "{\"error\":\"Sign in first\"}"); return false; }
  if (!s->admin) { jsonResponse(403, "{\"error\":\"Admin role required\"}"); return false; }
  return true;
}
String sessionJson() { return "{\"username\":"+quote(DASHBOARD_USERNAME)+",\"role\":\"admin\"}"; }
String cardsJson() {
  String out="{\"editable\":"+String(registryWritable?"true":"false")+",\"revision\":"+String(registryRevision)+",\"needsProvisioning\":"+String(adminCount()==0?"true":"false")+",\"cards\":[";
  for(unsigned i=0;i<registry.count;++i) { const auto &c=registry.cards[i];if(i) out+=',';
    out+="{\"uid\":"+quote(uidText(c.uid,c.length))+",\"name\":"+quote(c.name)+",\"role\":"+quote(c.admin?"Admin":"Employee")+",\"enabled\":"+String(c.enabled?"true":"false")+"}";
  }return out+"]}";
}
void manageCard(const String &operation) {
  if (!requireAdmin()) return;
  if (!registryWritable) { jsonResponse(503, "{\"error\":\"Registry storage unavailable\"}"); return; }
  if(adminCount()==0) { jsonResponse(409,"{\"error\":\"Use explicit first-admin setup before ordinary card management\"}"); return; }
  // Reject before touching the shared draft: a pending admin confirmation owns it.
  if(cardManagement.pending) { jsonResponse(409,"{\"error\":\"Another card management action awaits admin RFID verification\"}"); return; }
  if(server.arg("revision")!=String(registryRevision)) { jsonResponse(409,"{\"error\":\"Card registry changed; refresh\"}");return; }
  RegisteredCard input;
  if (!parseUid(server.arg("uid"), input)) { jsonResponse(400, "{\"error\":\"UID must contain exactly 4, 7 or 10 complete hex bytes\"}"); return; }
  int index = -1;
  for (size_t i = 0; i < registry.count; ++i) if (input.length == registry.cards[i].length && memcmp(input.uid, registry.cards[i].uid, input.length) == 0) index = i;
  if (operation == "add" && index >= 0) { jsonResponse(409, "{\"error\":\"Card already registered\"}"); return; }
  if (operation != "add" && index < 0) { jsonResponse(404, "{\"error\":\"Card not found\"}"); return; }
  if (operation == "add" && registry.count >= MAX_CARDS) { jsonResponse(409, "{\"error\":\"Card limit reached (32)\"}"); return; }
  CardRegistry &next=cardManagement.next;
  next=registry;
  if (operation == "remove") {
    for (size_t i = index; i + 1 < next.count; ++i) next.cards[i] = next.cards[i + 1];
    --next.count; next.cards[next.count] = RegisteredCard();
  } else {
    if (operation == "add") { index = next.count++; next.cards[index] = input; }
    auto &card = next.cards[index];
    if (operation == "add" || server.hasArg("name")) {
      String name = server.arg("name"); name.trim();
      if (!validCardName(name)) { jsonResponse(400, "{\"error\":\"Name must be 1-60 bytes without control characters\"}"); return; }
      memset(card.name, 0, sizeof(card.name)); name.toCharArray(card.name, sizeof(card.name));
    }
    if (operation == "add" || server.hasArg("role")) {
      String role = server.arg("role"); role.toLowerCase();
      if (role != "admin" && role != "employee" && role != "user") { jsonResponse(400, "{\"error\":\"Role must be Admin or Employee\"}"); return; }
      card.admin = role == "admin";
    }
    if (server.hasArg("enabled")) {
      const String enabled = server.arg("enabled");
      if (enabled != "true" && enabled != "false") { jsonResponse(400, "{\"error\":\"Invalid enabled value\"}"); return; }
      card.enabled = enabled == "true";
    }
  }
  bool hasAdmin=false;
  for(unsigned i=0;i<next.count;++i) if(next.cards[i].enabled && next.cards[i].admin) hasAdmin=true;
  if(!hasAdmin) { jsonResponse(409,"{\"error\":\"Keep at least one active admin card; empty-admin recovery requires explicit provisioning\"}"); return; }
  // A deliberate authenticated action stages changes. A later existing admin tap commits them.
  cardManagement.operation=operation; cardManagement.uid=server.arg("uid");
  cardManagement.first=false;cardManagement.scan=scanSequence;cardManagement.pending=true; cardManagement.revision=registryRevision; cardManagement.expires=millis()+60000;
  cardManagement.result="Tap an existing registered admin RFID card within 60 seconds to confirm "+operation+" "+cardManagement.uid;
  logEvent("card-management",cardManagement.result);
  jsonResponse(202,cardsJson());
}
void loginDashboard() {
  if (!sameOriginRequest()) { jsonResponse(403, "{\"error\":\"Origin rejected\"}"); return; }
  if (loginFailures >= 5 && millis() - lastLoginFailure < 30000UL) {
    jsonResponse(429, "{\"error\":\"Try again in 30 seconds\"}"); return;
  }
  if (millis() - lastLoginFailure >= 30000UL) loginFailures = 0;
  if (server.arg("username") != DASHBOARD_USERNAME || server.arg("password") != DASHBOARD_PASSWORD) {
    ++loginFailures; lastLoginFailure = millis();
    jsonResponse(401, "{\"error\":\"Incorrect username or password\"}"); return;
  }
  loginFailures = 0;
  LoginSession *slot = currentSession();
  if (!slot) {
    slot = &sessions[0];
    for (auto &s : sessions) {
      if (s.token.isEmpty() || millis() - s.started >= SESSION_LIFETIME_MS) { slot = &s; break; }
      if (millis() - s.started > millis() - slot->started) slot = &s;
    }
  }
  byte bytes[32]; esp_fill_random(bytes, sizeof(bytes));
  String token; token.reserve(64);
  for (byte b : bytes) { char hex[3]; snprintf(hex, sizeof(hex), "%02x", b); token += hex; }
  slot->token = token; slot->started = millis(); slot->admin = true;
  server.sendHeader("Set-Cookie", "ztusb_session=" + token + "; Path=/; HttpOnly; SameSite=Strict; Max-Age=28800");
  logEvent("admin", "Browser administrator signed in."); jsonResponse(200, sessionJson());
}
void provisionFirstAdmin() {
  if(!requireAdmin()) return;
  if(!registryWritable || adminCount()!=0 || cardManagement.pending) { jsonResponse(409,"{\"error\":\"Provisioning only when valid storage has no active admin and no pending action\"}");return; }
  RegisteredCard input;String name=server.arg("name");name.trim();
  if(!parseUid(server.arg("uid"),input) || !validCardName(name)) { jsonResponse(400,"{\"error\":\"Enter the scanned UID and a 1-60 byte name\"}");return; }
  if(server.arg("confirm")!="FIRST_ADMIN") { jsonResponse(400,"{\"error\":\"Explicit FIRST_ADMIN confirmation required\"}");return; }
  auto &next=cardManagement.next;next=registry;
  int index=findCard(input.uid,input.length);
  if(index<0) { if(next.count>=MAX_CARDS) { jsonResponse(409,"{\"error\":\"Registry full\"}");return; }index=next.count++; }
  input.admin=true;input.enabled=true;name.toCharArray(input.name,sizeof(input.name));next.cards[index]=input;
  cardManagement.target=input;cardManagement.first=true;cardManagement.pending=true;cardManagement.revision=registryRevision;
  cardManagement.expires=millis()+60000;cardManagement.scan=scanSequence;cardManagement.operation="first-admin provisioning";cardManagement.uid=uidText(input.uid,input.length);
  cardManagement.result="FIRST ADMIN SETUP ARMED: remove and retap exactly "+cardManagement.uid+" within60seconds. No role is saved until that tap.";
  logEvent("card-management",cardManagement.result);jsonResponse(202,cardsJson());
}
