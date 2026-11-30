import { useEffect, useState } from "react";
import "./App.css";
type Msg = Record<string, any>;
const API = "http://127.0.0.1:8000";
const fmt = (v: unknown, d = 0) =>
  typeof v === "number" && Number.isFinite(v) ? v.toFixed(d) : "—";
const tone = (s?: string) =>
  ["NOMINAL", "OK", "PLAYING"].includes(s ?? "")
    ? "good"
    : ["DEGRADED", "WAITING", "PAUSED", "INITIALIZING", "FINISHED"].includes(
          s ?? "",
        )
      ? "warn"
      : s
        ? "bad"
        : "muted";
const pages = [
  "Overview",
  "Flight deck",
  "Telemetry",
  "ARINC 429",
  "AFDX",
  "Diagnostics",
  "Event log",
];
function Instruments({ f }: { f?: Msg }) {
  const valid =
    typeof f?.pitch_deg === "number" && typeof f?.roll_deg === "number";
  return (
    <div className="instruments">
      <svg
        viewBox="0 0 600 290"
        role="img"
        aria-label="Recorded flight attitude and airspeed altitude tapes"
      >
        <defs>
          <clipPath id="att">
            <rect x="100" y="10" width="400" height="240" rx="5" />
          </clipPath>
        </defs>
        <rect x="100" y="10" width="400" height="240" fill="#242428" />
        {valid ? (
          <g clipPath="url(#att)">
            <g
              transform={`translate(300 130) rotate(${-f!.roll_deg}) translate(0 ${f!.pitch_deg * 4})`}
            >
              <rect
                x="-900"
                y="-900"
                width="1800"
                height="900"
                fill="#426d90"
              />
              <rect x="-900" y="0" width="1800" height="900" fill="#80634a" />
              <path d="M-900 0H900" stroke="white" strokeWidth="2" />
              {[-30, -20, -10, 10, 20, 30].map((x) => (
                <g key={x}>
                  <path d={`M-38 ${-x * 4}H38`} stroke="white" />
                  <text x="45" y={-x * 4 + 4} fill="white" fontSize="12">
                    {x}
                  </text>
                </g>
              ))}
            </g>
          </g>
        ) : (
          <text x="300" y="130" textAnchor="middle" fill="#ddd">
            Attitude unavailable
          </text>
        )}
        {valid && (
          <path
            d="M230 130H280L290 140 M370 130H320L310 140"
            stroke="#ffda77"
            strokeWidth="4"
            fill="none"
          />
        )}
        {[
          { x: 5, k: "ias_kt", step: 10, title: "IAS · kt" },
          { x: 505, k: "baro_altitude_ft", step: 100, title: "ALT · ft" },
        ].map((t) => (
          <g key={t.k}>
            <rect
              x={t.x}
              y="10"
              width="90"
              height="240"
              rx="4"
              fill="#252529"
            />
            {typeof f?.[t.k] === "number" &&
              [-2, -1, 0, 1, 2].map((i) => (
                <text
                  key={i}
                  x={t.x + 45}
                  y={134 - i * 45}
                  textAnchor="middle"
                  fill="#aaa"
                  fontSize="13"
                >
                  {Math.round(f[t.k] / t.step) * t.step + i * t.step}
                </text>
              ))}
            <rect
              x={t.x + 3}
              y="112"
              width="84"
              height="36"
              rx="3"
              fill="#101012"
              stroke="#777"
            />
            <text
              x={t.x + 45}
              y="135"
              fill="white"
              textAnchor="middle"
              fontSize="19"
            >
              {fmt(f?.[t.k])}
            </text>
            <text
              x={t.x + 45}
              y="273"
              textAnchor="middle"
              fill="#aaa"
              fontSize="12"
            >
              {t.title}
            </text>
          </g>
        ))}
        <text x="300" y="273" textAnchor="middle" fill="#ddd" fontSize="15">
          HDG {fmt(f?.heading_deg)}° · VSI {fmt(f?.vertical_speed_fpm)} ft/min
        </text>
      </svg>
    </div>
  );
}
function Plot({
  samples,
  k,
  label,
  unit,
}: {
  samples: Msg[];
  k: string;
  label: string;
  unit: string;
}) {
  const values = samples.filter((m) => typeof m[k] === "number");
  const lo = Math.min(...values.map((m) => m[k]));
  const hi = Math.max(...values.map((m) => m[k]));
  const start = samples[0]?.position_ms ?? 0;
  const end = samples.at(-1)?.position_ms ?? start;
  const x = (m: Msg) =>
    65 + (510 * (m.position_ms - start)) / Math.max(1, end - start);
  const y = (m: Msg) => 145 - (115 * (m[k] - lo)) / Math.max(1, hi - lo);
  return (
    <section>
      <h2>
        {label}
        <small>{unit}</small>
      </h2>
      {values.length < 2 ? (
        <p>Waiting for recorded samples</p>
      ) : (
        <svg viewBox="0 0 600 180" width="100%">
          {[0, 0.5, 1].map((t) => (
            <g key={t}>
              <path d={`M65 ${145 - t * 115}H575`} stroke="#38383e" />
              <text
                x="58"
                y={149 - t * 115}
                textAnchor="end"
                fill="#aaa"
                fontSize="11"
              >
                {fmt(lo + (hi - lo) * t, 1)}
              </text>
            </g>
          ))}
          <polyline
            points={values.map((m) => `${x(m)},${y(m)}`).join(" ")}
            fill="none"
            stroke="#a5a7f5"
            strokeWidth="2"
          />
          <text x="65" y="165" fill="#aaa" fontSize="11">
            {fmt(start / 1000)} s
          </text>
          <text x="575" y="165" textAnchor="end" fill="#aaa" fontSize="11">
            {fmt(end / 1000)} s
          </text>
        </svg>
      )}
    </section>
  );
}
function App() {
  const [page, setPage] = useState("Overview");
  const [palette, setPalette] = useState(false);
  const [query, setQuery] = useState("");
  const [samples, setSamples] = useState<Msg[]>([]);
  useEffect(() => {
    const key = (e: KeyboardEvent) => {
      if ((e.ctrlKey || e.metaKey) && e.key.toLowerCase() === "k") {
        e.preventDefault();
        setPalette((p) => !p);
      }
      if (e.key === "Escape") setPalette(false);
    };
    window.addEventListener("keydown", key);
    return () => window.removeEventListener("keydown", key);
  }, []);
  const [data, setData] = useState<Record<string, Msg>>({});
  const [connected, setConnected] = useState(false);
  const [logs, setLogs] = useState<string[]>([]);
  const [seek, setSeek] = useState("0");
  const [notice, setNotice] = useState("");
  useEffect(() => {
    let ws: WebSocket;
    let stopped = false;
    let timer: ReturnType<typeof setTimeout>;
    const connect = () => {
      if (stopped) return;
      ws = new WebSocket("ws://127.0.0.1:8000/ws");
      ws.onopen = () => {
        if (!stopped) setConnected(true);
      };
      ws.onmessage = (e) => {
        if (stopped) return;
        try {
          const m = JSON.parse(e.data);
          if (m.type === "flight")
            setSamples((p) => {
              const last = p.at(-1);
              if (last && m.position_ms === last.position_ms) return p;
              return [
                ...(last && m.position_ms < last.position_ms ? [] : p),
                m,
              ].slice(-600);
            });
          if (m.type === "snapshot") setData(m.data);
          else if (m.type === "log")
            setLogs((p) => [...p, m.message].slice(-300));
          else if (
            [
              "flight",
              "voter",
              "arinc429",
              "afdx",
              "health",
              "diagnosis",
            ].includes(m.type)
          )
            setData((p) => ({
              ...p,
              [m.type === "health" ? `health_${m.component_id}` : m.type]: m,
            }));
        } catch {
          setNotice("Invalid telemetry received");
        }
      };
      ws.onclose = () => {
        if (!stopped) {
          setConnected(false);
          timer = setTimeout(connect, 2000);
        }
      };
      ws.onerror = () => ws.close();
    };
    connect();
    return () => {
      stopped = true;
      clearTimeout(timer);
      ws?.close();
    };
  }, []);
  async function command(c: string) {
    try {
      const r = await fetch(API + "/api/command", {
        method: "POST",
        headers: { "Content-Type": "application/json" },
        body: JSON.stringify({ command: c }),
      });
      if (!r.ok) throw Error(String(r.status));
      setNotice("Forwarded (execution not confirmed): " + c);
    } catch {
      setNotice("Forwarding failed: " + c);
    }
  }
  const f = data.flight,
    v = data.voter,
    a = data.arinc429,
    n = data.afdx,
    d = data.diagnosis;
  const btn = (c: string, label = c) => (
    <button disabled={!connected} onClick={() => void command(c)}>
      {label}
    </button>
  );
  const metrics = [
    ["Barometric altitude", "baro_altitude_ft", "ft", 0],
    ["Indicated airspeed", "ias_kt", "kt", 1],
    ["Heading", "heading_deg", "°", 1],
    ["Vertical speed", "vertical_speed_fpm", "ft/min", 0],
    ["Pitch", "pitch_deg", "°", 1],
    ["Roll", "roll_deg", "°", 1],
    ["Ground speed", "ground_speed_kt", "kt", 1],
    ["True airspeed", "tas_kt", "kt", 1],
    ["Outside temperature", "outside_temperature_c", "°C", 1],
    ["Engine speed", "engine_rpm", "RPM", 0],
    ["Bus voltage", "bus_voltage_v", "V", 1],
    ["Fuel flow", "fuel_flow_gph", "gph", 1],
  ] as const;
  return (
    <div className="shell">
      <aside>
        <div className="brand">
          ◈ <b>Altair</b>
        </div>
        <button
          className="search"
          onClick={() => {
            setQuery("");
            setPalette(true);
          }}
        >
          Search workspace <kbd>Ctrl K</kbd>
        </button>
        <small>Workspace</small>
        {pages.map((name, i) => (
          <button
            key={name}
            className={page === name ? "active" : ""}
            onClick={() => setPage(name)}
          >
            <span>{["◫", "✈", "⌁", "▤", "⌘", "⊕", "≡"][i]}</span>
            {name}
          </button>
        ))}
        <div className="sidebottom">
          <span className={connected ? "good" : "bad"}>
            ● {connected ? "Connected" : "Disconnected"}
          </span>
          <small>Host simulation</small>
        </div>
      </aside>
      <div className="workspace">
        <header>
          <div>
            <h1>{page}</h1>
            <small>Cirrus SR22 Turbo · Avionics workstation</small>
          </div>
          <span className={connected ? "good" : "bad"}>
            {connected ? "● CONNECTED" : "● DISCONNECTED"}
          </span>
        </header>
        <nav>
          {btn("play", "Play")}
          {btn("pause", "Pause")}
          {btn("restart", "Restart")}
          <select
            aria-label="Replay speed"
            disabled={!connected}
            value={f?.speed ?? 10}
            onChange={(e) => void command("speed " + e.target.value)}
          >
            {[1, 2, 5, 10, 60].map((s) => (
              <option key={s} value={s}>
                {s}×
              </option>
            ))}
          </select>
          <input
            aria-label="Seek seconds"
            type="number"
            min="0"
            max="4220"
            value={seek}
            onChange={(e) => setSeek(e.target.value)}
          />
          <button
            disabled={
              !connected ||
              seek.trim() === "" ||
              !Number.isFinite(+seek) ||
              +seek < 0 ||
              +seek > 4220
            }
            onClick={() => void command("seek " + Math.round(+seek * 1000))}
          >
            Seek (s)
          </button>
          <span className={tone(f?.state)}>{f?.state ?? "WAITING"}</span>
          <span>
            Replay{" "}
            {fmt(f?.position_ms == null ? null : f.position_ms / 1000, 1)} s /
            4220 s
          </span>
          <span>
            Runtime {fmt(f?.runtime_ms == null ? null : f.runtime_ms / 1000, 1)}{" "}
            s
          </span>
        </nav>
        <div className="notice">
          {!connected ? "Disconnected: displayed data may be stale. " : ""}
          {notice}
        </div>
        <main data-page={page}>
          {(page === "Overview" || page === "Flight deck") && (
            <section className="wide flight-display">
              <h2>
                Primary flight display <small>Recorded data</small>
              </h2>
              <Instruments f={f} />
            </section>
          )}
          {page === "Telemetry" && (
            <>
              {[
                ["baro_altitude_ft", "Altitude", "ft"],
                ["ias_kt", "Indicated airspeed", "kt"],
                ["pitch_deg", "Pitch", "deg"],
                ["roll_deg", "Roll", "deg"],
                ["vertical_speed_fpm", "Vertical speed", "ft/min"],
                ["engine_rpm", "Engine speed", "RPM"],
              ].map(([k, label, unit]) => (
                <Plot
                  key={k}
                  samples={samples}
                  k={k}
                  label={label}
                  unit={unit}
                />
              ))}
            </>
          )}
          <section className="wide flight-data">
            <h2>
              Flight measurements{" "}
              <small>Recorded sample age: {fmt(f?.sample_age_ms)} ms</small>
            </h2>
            <div className="metrics">
              {metrics.map(([label, key, unit, dp]) => (
                <div key={key}>
                  <label>{label}</label>
                  <strong>
                    {fmt(f?.[key], dp)} <small>{unit}</small>
                  </strong>
                </div>
              ))}
            </div>
          </section>
          <section className="voter">
            <h2>
              Sensor redundancy{" "}
              <span className={tone(v?.state)}>{v?.state ?? "—"}</span>
            </h2>
            <table>
              <thead>
                <tr>
                  <th>Channel</th>
                  <th>Altitude (ft)</th>
                  <th>Vote</th>
                </tr>
              </thead>
              <tbody>
                {[0, 1, 2].map((i) => (
                  <tr key={i}>
                    <td>{"ABC"[i]}</td>
                    <td>{fmt(v?.channels?.[i]?.value)}</td>
                    <td
                      className={
                        !v
                          ? "muted"
                          : v.accepted_mask & (1 << i)
                            ? "good"
                            : "bad"
                      }
                    >
                      {!v
                        ? "—"
                        : !v.channels?.[i]?.valid
                          ? "INVALID"
                          : v.accepted_mask & (1 << i)
                            ? "ACCEPTED"
                            : "REJECTED"}
                    </td>
                  </tr>
                ))}
              </tbody>
            </table>
            <p>
              Voted altitude:{" "}
              <b>
                {v?.output_valid
                  ? fmt(v.output) + " ft"
                  : "INVALID / UNAVAILABLE"}
              </b>
            </p>
            <div className="controls">
              {btn("voter b fault", "Fault B")}
              {btn("voter c fault", "Fault C")}
              {btn("voter clear", "Clear faults")}
            </div>
          </section>
          <section className="afdx">
            <h2>
              AFDX network{" "}
              <span className={tone(n?.state)}>{n?.state ?? "—"}</span>
            </h2>
            <svg viewBox="0 0 400 110" className="network">
              <g fill="none" strokeWidth="2">
                <path
                  d="M65 55 H100 V25 H300 V55 H335"
                  stroke={
                    !n
                      ? "#52606d"
                      : n.network_a?.operational
                        ? "#55c99b"
                        : "#ed7777"
                  }
                />
                <path
                  d="M65 55 H100 V85 H300 V55 H335"
                  stroke={
                    !n
                      ? "#52606d"
                      : n.network_b?.operational
                        ? "#55c99b"
                        : "#ed7777"
                  }
                />
              </g>
              {[
                [5, 40, "TX"],
                [170, 10, "NET A"],
                [170, 70, "NET B"],
                [335, 40, "RX"],
              ].map(([x, y, t]) => (
                <g key={t}>
                  <rect
                    x={x}
                    y={y}
                    width="60"
                    height="30"
                    fill="#182630"
                    stroke="#52606d"
                  />
                  <text
                    x={Number(x) + 30}
                    y={Number(y) + 19}
                    textAnchor="middle"
                    fill="#dce5ed"
                    fontSize="12"
                  >
                    {t}
                  </text>
                </g>
              ))}
            </svg>
            <div className="pairs">
              {[
                "sent",
                "accepted",
                "duplicates",
                "sequence_errors",
                "rejected",
                "invalid_frames",
              ].map((k) => (
                <div key={k}>
                  {k.replaceAll("_", " ")} <b>{fmt(n?.[k])}</b>
                </div>
              ))}
            </div>
            <table>
              <tbody>
                {["a", "b"].map((k) => (
                  <tr key={k}>
                    <td>Network {k.toUpperCase()}</td>
                    <td>
                      {n
                        ? n["network_" + k]?.operational
                          ? "UP"
                          : "DOWN"
                        : "—"}
                    </td>
                    <td>{fmt(n?.["network_" + k]?.dropped)} drops</td>
                    <td>
                      {btn(`network ${k} down`, "Down")}{" "}
                      {btn(`network ${k} up`, "Up")}
                    </td>
                  </tr>
                ))}
              </tbody>
            </table>
          </section>
          <section className="arinc">
            <h2>ARINC 429</h2>
            <strong className="word">{a?.hex ?? "—"}</strong>
            <div className="bits">
              {Array.from({ length: 32 }, (_, i) => (
                <span
                  key={i}
                  className={
                    i === 0
                      ? "parity"
                      : i < 3
                        ? "ssm"
                        : i < 22
                          ? "payload"
                          : i < 24
                            ? "sdi"
                            : "labelbit"
                  }
                >
                  {a ? (a.word >>> (31 - i)) & 1 : "·"}
                </span>
              ))}
            </div>
            <small>
              Parity / SSM / Data / SDI / Label (software bit order)
            </small>
            <div className="pairs">
              {[
                ["Label", a?.label],
                ["SDI", a?.sdi],
                ["Data", a?.data],
                ["SSM", a?.ssm],
              ].map(([k, x]) => (
                <div key={k}>
                  {k}
                  <b>{x ?? "—"}</b>
                </div>
              ))}
            </div>
            <p className={!a ? "muted" : a.parity_valid ? "good" : "bad"}>
              {!a
                ? "WAITING"
                : a.parity_valid
                  ? "ODD PARITY VALID"
                  : "PARITY ERROR"}
            </p>
            <small>
              Last received word at {fmt(a?.runtime_ms)} ms; not a freshness
              guarantee.
            </small>
          </section>
          <section className="health">
            <h2>Health & diagnosis</h2>
            <p className={tone(d?.state)}>{d?.state ?? "WAITING"}</p>
            <table>
              <thead>
                <tr>
                  <th>Component</th>
                  <th>State</th>
                  <th>Heartbeats</th>
                  <th>Timeouts</th>
                </tr>
              </thead>
              <tbody>
                {["Sensor", "Communication", "Receiver"].map((name, i) => {
                  const h = data["health_" + i];
                  return (
                    <tr key={name}>
                      <td>{name}</td>
                      <td className={tone(h?.state)}>{h?.state ?? "—"}</td>
                      <td>{fmt(h?.heartbeats)}</td>
                      <td>{fmt(h?.timeouts)}</td>
                    </tr>
                  );
                })}
              </tbody>
            </table>
            <p>
              Downstream data loss:{" "}
              {d ? (d.downstream_data_loss ? "YES" : "NO") : "—"}
            </p>
            {btn("sensor fault", "Inject sensor interruption")}
          </section>
          <section className="wide events">
            <h2>Engineering event log</h2>
            <pre>
              {logs.length
                ? logs.slice(-80).join("\n")
                : "Waiting for live events..."}
            </pre>
          </section>
        </main>
        <footer>ALTAIR / HOST SIMULATION · NOT CERTIFIED AVIONICS</footer>
      </div>
      {palette && (
        <div className="overlay" onClick={() => setPalette(false)}>
          <div
            className="palette"
            role="dialog"
            aria-label="Command palette"
            onClick={(e) => e.stopPropagation()}
          >
            <input
              autoFocus
              placeholder="Search pages or commands…"
              value={query}
              onChange={(e) => setQuery(e.target.value)}
            />
            {pages
              .filter((n) => n.toLowerCase().includes(query.toLowerCase()))
              .map((n) => (
                <button
                  key={n}
                  onClick={() => {
                    setPage(n);
                    setPalette(false);
                  }}
                >
                  {n}
                  <small>Open workspace</small>
                </button>
              ))}
            {["play", "pause", "restart", "sensor fault", "voter clear"]
              .filter((c) => c.includes(query.toLowerCase()))
              .map((c) => (
                <button
                  key={c}
                  disabled={!connected}
                  onClick={() => {
                    void command(c);
                    setPalette(false);
                  }}
                >
                  {c}
                  <small>Forward command</small>
                </button>
              ))}
          </div>
        </div>
      )}
    </div>
  );
}
export default App;
