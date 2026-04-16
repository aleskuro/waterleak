/**
 * ============================================================
 * IoT Water Leak Detection — Backend Server
 * ============================================================
 * Run:  node server.js
 * Port: 3000
 *
 * Endpoints:
 *   POST /data    ← ESP8266 posts sensor readings
 *   GET  /data    ← Dashboard fetches latest state
 *   GET  /        ← Serves index.html dashboard
 * ============================================================
 */

const express = require("express");
const path    = require("path");

const app  = express();
const PORT = 3000;

// ── Parse JSON bodies ──────────────────────────────────────
app.use(express.json());

// ── Serve static files (index.html) from same directory ───
app.use(express.static(path.join(__dirname)));

// ── In-memory store ────────────────────────────────────────
let latestData = {
  flow1:     0,
  flow2:     0,
  level:     0,
  leak:      false,
  updatedAt: null,
};

// History ring buffer (last 60 readings ≈ 2 min at 2s intervals)
const HISTORY_SIZE = 60;
const history = [];

// ── POST /data  — receive from ESP8266 ────────────────────
app.post("/data", (req, res) => {
  const { flow1, flow2, level, leak } = req.body;

  // Validate
  if (
    typeof flow1  !== "number" ||
    typeof flow2  !== "number" ||
    typeof level  !== "number" ||
    typeof leak   !== "boolean"
  ) {
    return res.status(400).json({ error: "Invalid payload" });
  }

  latestData = {
    flow1,
    flow2,
    level,
    leak,
    updatedAt: new Date().toISOString(),
  };

  // Push to history
  history.push({ ...latestData });
  if (history.length > HISTORY_SIZE) history.shift();

  console.log(
    `[${latestData.updatedAt}] F1=${flow1} F2=${flow2} ` +
    `Level=${level} Leak=${leak}`
  );

  res.json({ status: "ok", received: latestData });
});

// ── GET /data  — serve to dashboard ───────────────────────
app.get("/data", (req, res) => {
  res.json({ latest: latestData, history });
});

// ── GET /  — dashboard ─────────────────────────────────────
app.get("/", (req, res) => {
  res.sendFile(path.join(__dirname, "index.html"));
});

// ── Start ──────────────────────────────────────────────────
app.listen(PORT, "0.0.0.0", () => {
  console.log("╔══════════════════════════════════════════╗");
  console.log("║   IoT Leak Detection Server — RUNNING    ║");
  console.log(`║   http://localhost:${PORT}                  ║`);
  console.log("║   Listening on all interfaces (0.0.0.0)  ║");
  console.log("╚══════════════════════════════════════════╝");
  console.log("\nFind your local IP to set in esp8266.ino:");
  console.log("  Windows: ipconfig");
  console.log("  Linux/Mac: ifconfig or ip addr\n");
});