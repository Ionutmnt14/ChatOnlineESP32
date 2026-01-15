#include <WiFi.h>
#include <AsyncTCP.h>
#include <ESPAsyncWebServer.h>
#include <vector>

// --- CONFIGURARE WIFI ---
const char* ssid = "TP-Link_0E32";
const char* password = "72000847";

AsyncWebServer server(80);
AsyncWebSocket ws("/ws");

// Structura clientului pe server
struct ClientInfo {
uint32_t connId;       // ID-ul conexiunii WebSocket (se schimbă la reconnect)
String userId;        // ID-ul UNIC al utilizatorului (persistent din localStorage)
String name;          // Numele utilizatorului
String group;    // Camera curentă
bool isLoggedIn;
};
std::vector<ClientInfo> clients;

const char htmlPage[] PROGMEM = R"rawliteral(
<!DOCTYPE html>
<html lang="ro">
<head>
  <meta charset="UTF-8">
  <title>ESP32 Chat</title>
  <meta name="viewport" content="width=device-width, initial-scale=1">
  <style>
    * {
  margin: 0;
  padding: 0;
  box-sizing: border-box;
}
body {
  font-family: "Segoe UI", Arial, sans-serif;
  background: #0b0b0d;
  color: #fff;
  display: flex;
  flex-direction: column;
  align-items: center;
  justify-content: center;
  height: 100vh;
}

/* --- AUTH SCREENS --- */
#auth-container {
  width: 100%;
  height: 100%;
  position: absolute;
  top: 0;
  left: 0;
  background: #0b0b0d;
  z-index: 10;
  display: flex;
  align-items: center;
  justify-content: center;
}
.card {
  background: #1a1a1d;
  padding: 2rem;
  border-radius: 15px;
  box-shadow: 0 0 20px rgba(0, 188, 212, 0.2);
  text-align: center;
  width: 90%;
  max-width: 350px;
  display: none; /* Ascunse default */
}
.card.active {
  display: block;
  animation: popIn 0.3s ease;
}

h2 {
  color: #00bcd4;
  margin-bottom: 1rem;
}
p {
  color: #888;
  margin-bottom: 1.5rem;
  font-size: 0.9rem;
}

input {
  width: 100%;
  padding: 12px;
  margin-bottom: 15px;
  background: #333;
  border: 1px solid #444;
  color: white;
  border-radius: 6px;
  font-size: 16px;
  outline: none;
}
button {
  width: 100%;
  padding: 12px;
  background: #00bcd4;
  color: black;
  font-weight: bold;
  border: none;
  border-radius: 6px;
  cursor: pointer;
  font-size: 16px;
  transition: 0.3s;
  margin-bottom: 10px;
}
button:hover {
  background: #00acc1;
}
button.secondary {
  background: #333;
  color: #fff;
}
button.secondary:hover {
  background: #444;
}

.user-badge {
  background: #242427;
  padding: 10px;
  border-radius: 8px;
  margin-bottom: 20px;
  border: 1px solid #333;
}
.user-badge b {
  color: #00bcd4;
  font-size: 1.1rem;
}
.user-badge div {
  font-size: 0.7rem;
  color: #666;
  margin-top: 4px;
}

/* --- CHAT UI --- */
#app-container {
  display: none;
  width: 100%;
  height: 100%;
  flex-direction: column;
  align-items: center;
}

.chat-container {
  background: #1a1a1d;
  width: 95%;
  max-width: 500px;
  height: 85vh;
  border-radius: 15px;
  display: flex;
  flex-direction: column;
  margin-top: 20px;
  box-shadow: 0 0 10px #000;
  box-shadow: rgba(0, 188, 212, 0.2) 0px 14px 28px,
    rgba(0, 188, 212, 0.22) 0px 10px 10px;
}
.chat-header {
  display: flex;
  justify-content: space-between;
  align-items: center;
  background: #242427;
  padding: 10px 15px;
  border-bottom: 1px solid #333;
  border-radius: 15px 15px 0 0;
}
.dropdown {
  position: relative;
  width: 150px; /* modifică după preferință */
}

.dropdown select {
  width: 100%;
  padding: 10px 14px;
  font-size: 16px;
  background: #333;
  color: white;
  border: 2px solid #d0d0d0;
  border-radius: 8px;
  appearance: none;
  -webkit-appearance: none;
  -moz-appearance: none;
  cursor: pointer;
  font-weight: 500;
  transition: 0.2s ease;
}

/* Hover */
.dropdown select:hover {
  border-color: rgba(0, 188, 212, 0.2);
}

/* Focus */
.dropdown select:focus {
  border-color: rgba(0, 188, 212, 0.2);
  background: #333;
  outline: none;
}

/* Săgeata custom */
.dropdown::after {
  content: "▾"; /* săgeată minimală */
  font-size: 14px;
  color: white;
  position: absolute;
  right: 12px;
  top: 50%;
  transform: translateY(-50%);
  pointer-events: none;
}

#chat-box {
  flex: 1;
  padding: 15px;
  overflow-y: auto;
  display: flex;
  flex-direction: column;
  gap: 10px;
}
.msg {
  max-width: 75%;
  padding: 8px 12px;
  border-radius: 15px;
  font-size: 14px;
  display: flex;
  flex-direction: column;
}
.msg .sender {
  font-size: 10px;
  opacity: 0.7;
  font-weight: bold;
  margin-bottom: 2px;
}
.msg.own {
  align-self: flex-end;
  background: #00bcd4;
  color: #000;
  border-bottom-right-radius: 2px;
}
.msg.other {
  align-self: flex-start;
  background: #2e2e33;
  border-bottom-left-radius: 2px;
}

.input-bar {
  display: flex;
  gap: 8px;
  padding: 10px;
  background: #242427;
  border-top: 1px solid #333;
  border-radius: 0 0 15px 15px;
}
.input-bar input {
  margin: 0;
  border-radius: 20px;
}
.input-bar button {
  width: 40px;
  border-radius: 50%;
  margin: 0;
  display: flex;
  justify-content: center;
  align-items: center;
}

@keyframes popIn {
  from {
    opacity: 0;
    transform: scale(0.9);
  }
  to {
    opacity: 1;
    transform: scale(1);
  }
}

  </style>
</head>
<body>

  <div id="auth-container">
    
    <div id="register-card" class="card">
      <h2>🆕 Creare Cont</h2>
      <p>Creează un profil local pentru a intra în chat.</p>
      <input type="text" id="reg-name" placeholder="Numele tău (ex: Andrei)" maxlength="15">
      <button onclick="registerUser()">Creează Cont</button>
    </div>

    <div id="login-card" class="card">
      <h2>👋 Bine ai revenit!</h2>
      <div class="user-badge">
        <b id="display-name">...</b>
        <div id="display-id">ID: ...</div>
      </div>
      <button onclick="loginUser()">Conectare la Chat</button>
      <button class="secondary" onclick="logoutUser()">Șterge Cont / Ieșire</button>
    </div>

  </div>

  <div id="app-container">
    <div class="chat-container">
      <div class="chat-header">
        <span style="font-size: 14px; color: #aaa;">Chat: <b style="color:#fff" id="header-name"></b></span>
        <div class="dropdown"> 
        <select id="room" onchange="changeRoom()">
          <option value="general">General</option>
          <option value="tech">Tech</option>
          <option value="fun">Fun</option>
        </select>
        </div>
      </div>
      <div id="chat-box"></div>
      <div class="input-bar">
        <input id="msg" placeholder="Scrie un mesaj...">
        <button onclick="sendMessage()">➤</button>
      </div>
    </div>
  </div>

<script>
  // --- LOGICĂ UTILIZATOR ---
  let currentUser = null; // Obiect: { id, name }
  let ws;
  let currentRoom = "general";

  // Verificam localStorage la pornire
  window.onload = () => {
    const storedData = localStorage.getItem("espChatUser");
    
    if (storedData) {
      // Avem cont -> Arata Login
      currentUser = JSON.parse(storedData);
      document.getElementById("display-name").innerText = currentUser.name;
      document.getElementById("display-id").innerText = "ID: " + currentUser.id;
      document.getElementById("header-name").innerText = currentUser.name;
      showCard("login-card");
    } else {
      // Nu avem cont -> Arata Register
      showCard("register-card");
    }
  }

  function showCard(id) {
    document.querySelectorAll(".card").forEach(c => c.classList.remove("active"));
    document.getElementById(id).classList.add("active");
  }

  // 1. INREGISTRARE
  function registerUser() {
    const name = document.getElementById("reg-name").value.trim();
    if (name.length < 3) return alert("Nume prea scurt!");

    // Generare ID Unic (UUID simplificat)
    const uniqueId = 'user_' + Math.random().toString(36).substr(2, 9) + Date.now().toString(36);
    
    currentUser = { id: uniqueId, name: name };
    localStorage.setItem("espChatUser", JSON.stringify(currentUser));

    // Refresh pentru a merge la login flow
    window.location.reload();
  }

  // 2. LOGIN (Conectare efectiva)
  function loginUser() {
    document.getElementById("auth-container").style.display = "none";
    document.getElementById("app-container").style.display = "flex";
    initWebSocket();
  }

  // 3. LOGOUT (Sterge datele locale)
  function logoutUser() {
    if(confirm("Sigur vrei să ștergi contul de pe acest dispozitiv?")) {
      localStorage.removeItem("espChatUser");
      window.location.reload();
    }
  }

  // --- LOGICĂ WEBSOCKET ---
  function initWebSocket() {
    ws = new WebSocket(`ws://${window.location.host}/ws`);
    
    ws.onopen = () => {
      console.log("WS Connected");
      // Protocol LOGIN: ID_UNIC : NUME : CAMERA
      ws.send(`LOGIN:${currentUser.id}:${currentUser.name}:${currentRoom}`);
    };

    ws.onmessage = (event) => {
      const parts = event.data.split(':'); // ROOM : USER_ID : NAME : TEXT
      if(parts.length < 4) return;

      const room = parts[0];
      const senderId = parts[1];
      const senderName = parts[2];
      const text = parts.slice(3).join(':');

      if(room === currentRoom) {
        appendMessage(senderName, text, senderId === currentUser.id);
      }
    };
    
    ws.onclose = () => setTimeout(initWebSocket, 2000);
  }

  function changeRoom() {
    const newRoom = document.getElementById('room').value;
    if (newRoom === currentRoom) return;
    
    currentRoom = newRoom;
    document.getElementById('chat-box').innerHTML = '';
    ws.send(`JOIN:${currentRoom}`);
    
    const sysDiv = document.createElement('div');
    sysDiv.style.textAlign = "center"; sysDiv.style.opacity = "0.5"; sysDiv.style.fontSize = "12px"; sysDiv.innerText = `Ai intrat în ${currentRoom}`;
    document.getElementById('chat-box').appendChild(sysDiv);
  }

  function sendMessage() {
    const input = document.getElementById('msg');
    const txt = input.value.trim();
    if(!txt) return;
    
    // Protocol MSG: TEXT (Serverul stie cine sunt dupa conexiune)
    ws.send(`MSG:${txt}`);
    
    appendMessage("Eu", txt, true);
    input.value = '';
  }
  
  document.getElementById('msg').addEventListener('keypress', e => {if(e.key==='Enter') sendMessage()});

  function appendMessage(name, text, isOwn) {
    const box = document.getElementById('chat-box');
    const div = document.createElement('div');
    div.className = `msg ${isOwn ? 'own' : 'other'}`;
    
    if(!isOwn) div.innerHTML = `<div class="sender">${name}</div>${text}`;
    else div.innerText = text;

    box.appendChild(div); 
    box.scrollTop = box.scrollHeight;
  }
</script>
</body>
</html>
)rawliteral";

// --- C++ BACKEND ---

void onWsEvent(AsyncWebSocket *server, AsyncWebSocketClient *client, AwsEventType type, void *arg, uint8_t *data, size_t len) {
  if (type == WS_EVT_CONNECT) {
    // Adaugam clientul in lista, dar marcat ca ne-logat
    clients.push_back({client->id(), "", "", "", false});
  }
  else if (type == WS_EVT_DISCONNECT) {
    // Stergem clientul
    clients.erase(std::remove_if(clients.begin(), clients.end(),
                  [client](const ClientInfo& c){return c.connId == client->id();}),
                  clients.end());
  }
  else if (type == WS_EVT_DATA) {
    String msg = "";
    for (size_t i = 0; i < len; i++) msg += (char)data[i];

    // Parsing
    ClientInfo* sender = nullptr;
    for (auto &c : clients) { if (c.connId == client->id()) { sender = &c; break; } }
    if (!sender) return;

    // 1. LOGIN PACKET: LOGIN:USER_ID:NUME:CAMERA
    if (msg.startsWith("LOGIN:")) {
      int p1 = msg.indexOf(':', 6);
      int p2 = msg.indexOf(':', p1 + 1);
      
      if (p1 != -1 && p2 != -1) {
        sender->userId = msg.substring(6, p1);
        sender->name = msg.substring(p1 + 1, p2);
        sender->group = msg.substring(p2 + 1);
        sender->isLoggedIn = true;
        Serial.printf("User Logat: %s (ID: %s)\n", sender->name.c_str(), sender->userId.c_str());
      }
    }
    // 2. JOIN ROOM
    else if (msg.startsWith("JOIN:") && sender->isLoggedIn) {
      sender->group = msg.substring(5);
    }
    // 3. MESSAGE: MSG:TEXT
    else if (msg.startsWith("MSG:") && sender->isLoggedIn) {
      String text = msg.substring(4);
      // Trimitem catre toti din acelasi grup
      // Format trimis: ROOM : USER_ID : NUME : TEXT
      String packet = sender->group + ":" + sender->userId + ":" + sender->name + ":" + text;

      for (auto &c : clients) {
        if (c.connId != client->id() && c.group == sender->group && c.isLoggedIn) {
           ws.client(c.connId)->text(packet);
        }
      }
    }
  }
}

void setup() {
  Serial.begin(115200);
  WiFi.begin(ssid, password);
  while (WiFi.status() != WL_CONNECTED) delay(500);
  Serial.println(WiFi.localIP());

  ws.onEvent(onWsEvent);
  server.addHandler(&ws);
  server.on("/", HTTP_GET, [](AsyncWebServerRequest *req){ req->send_P(200, "text/html", htmlPage); });
  server.begin();
}

void loop() {
  ws.cleanupClients();
}