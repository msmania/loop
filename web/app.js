// Shows one or more fields. The page connects to the ones listed in
// ?fields=host:port/name,host:port/name, or to all of the server it came from.
// Without a name, it is the server's first field.
// Each has a tab. Fields in the background stay connected but are not drawn.

const ACTIONS = ["wandering", "going for food", "going for a mate", "hunting", "fleeing"];
const SPEEDS = [1, 5, 20, 50];
const BEAT = 100; // ms between states, as in server.go

const el = (tag, text, className = "") => Object.assign(document.createElement(tag), { textContent: text, className });

class Field {
  constructor(address) {
    this.address = address;
    this.root = document.getElementById("field").content.firstElementChild.cloneNode(true);
    this.$ = (selector) => this.root.querySelector(selector);
    this.ctx = this.$("canvas").getContext("2d");
    this.selected = null;
    this.tab = el("button", "");
    this.tab.append(el("span", ""), el("small", ""));
    this.tab.setAttribute("role", "tab");
    this.tab.onclick = () => show(this);
    this.name = address;
    this.label("…");

    this.$(".play").onclick = () => this.send({ cmd: this.state?.paused ? "play" : "pause" });
    this.$(".reset").onclick = () => this.send({ cmd: "reset" });
    this.$(".remove").onclick = () => removeField(this);
    this.$(".spawn").onsubmit = (e) => {
      e.preventDefault();
      const f = e.target.elements;
      this.send({ cmd: "spawn", count: f.count.valueAsNumber, genome: f.genome.value.trim() });
    };
    for (const speed of SPEEDS) {
      const b = el("button", `${speed}×`);
      b.onclick = () => this.send({ cmd: "speed", speed });
      this.$(".speeds").append(b);
    }
    this.$("canvas").onclick = (e) => this.select(e);
    this.inspector = setInterval(() => this.selected && this.send({ cmd: "inspect", id: this.selected }), 500);
    this.connect();
  }

  connect() {
    this.status("connecting…");
    const scheme = location.protocol === "https:" ? "wss" : "ws";
    const [host, name] = this.address.split("/");
    this.socket = new WebSocket(`${scheme}://${host}/ws${name ? `/${name}` : ""}`);
    this.socket.onmessage = (e) => this.receive(JSON.parse(e.data));
    this.socket.onclose = () => {
      if (this.closed) return;
      this.status("not connected, retrying…");
      this.label("offline");
      this.retry = setTimeout(() => this.connect(), 2000);
    };
  }

  close() {
    this.closed = true;
    clearInterval(this.inspector);
    clearTimeout(this.retry);
    this.socket.close();
    this.root.remove();
    this.tab.remove();
  }

  label(count) {
    this.$("h2").textContent = this.name;
    this.root.setAttribute("aria-label", this.name);
    this.tab.firstChild.textContent = this.name;
    this.tab.lastChild.textContent = count;
  }

  send(command) {
    if (this.socket.readyState === WebSocket.OPEN) this.socket.send(JSON.stringify(command));
  }

  status(text) { this.$(".status").textContent = text; }

  receive(msg) {
    if (msg.type === "hello") {
      this.info = msg;
      this.name = msg.field.name;
      this.root.style.setProperty("--aspect", msg.field.width / msg.field.height);
      this.$("canvas").style.aspectRatio = "var(--aspect)";
    } else if (msg.type === "state") {
      this.update(msg);
    } else if (msg.type === "entity") {
      if (msg.id === this.selected) this.showEntity(msg);
    } else if (msg.type === "error") {
      alert(msg.error);
    }
  }

  update(state) {
    if (this.state && (state.seed !== this.state.seed || state.tick < this.state.tick)) {
      this.selected = null;
      this.$(".selected").textContent = "Click an entity.";
      this.$(".events").replaceChildren();
    }
    // Keep where everything was, to draw smooth movement between two states.
    this.before = new Map(this.state?.entities.map((e) => [e[0], e]));
    this.state = state;
    this.since = performance.now();

    const alive = state.entities.length;
    this.label(alive.toLocaleString());
    this.status(`tick ${state.tick.toLocaleString()}${alive ? "" : " · extinct, spawn some to restart"}`);
    this.$(".play").textContent = state.paused ? "Play" : "Pause";
    [...this.$(".speeds").children].forEach((b, i) => b.classList.toggle("on", SPEEDS[i] === state.speed));
    const rows = [["Alive", alive], ["Generation", state.generation], ["Births", state.births]];
    for (const cause of ["starved", "killed", "old age"]) rows.push([`Deaths, ${cause}`, state.deaths[cause] ?? 0]);
    this.$(".stats").replaceChildren(...rows.flatMap(([k, v]) => [el("dt", k), el("dd", v.toLocaleString())]));
    if (alive) this.showGenes(this.$(".mean"), state.meanTraits, state.meanGenome);
    this.showEvents(state.events ?? []);
  }

  showGenes(box, traits, genome) {
    if (box.dataset.genome === genome) return; // leave a text selection alone
    box.dataset.genome = genome;
    const rows = this.info.genes.map((gene, i) => {
      const row = el("div", "", "gene");
      const track = el("div", ""), fill = el("i", "");
      fill.style.width = `${(100 * (traits[i] - gene.min)) / (gene.max - gene.min)}%`;
      track.append(fill);
      row.title = gene.help;
      row.append(el("span", gene.name), track, el("b", traits[i].toFixed(2)));
      return row;
    });
    box.replaceChildren(...rows, el("code", genome));
  }

  showEntity(e) {
    const box = this.$(".selected");
    if (!e.alive) {
      this.selected = null;
      box.textContent = `#${e.id} has died.`;
      return;
    }
    if (!box.querySelector(".genes")) box.replaceChildren(el("p", "", "facts"), el("div", "", "genes"));
    const from = e.parents[0] ? `child of #${e.parents[0]} and #${e.parents[1]}` : "spawned";
    box.querySelector(".facts").textContent =
      `#${e.id}, ${ACTIONS[e.action]}. Energy ${Math.round(e.energy)} of ${Math.round(e.capacity)}, age ${e.age}, ` +
      `generation ${e.generation}, ${from}, ${e.children} ${e.children === 1 ? "child" : "children"}.`;
    this.showGenes(box.querySelector(".genes"), e.traits, e.genome);
  }

  showEvents(events) {
    const list = this.$(".events");
    const fights = this.$(".fights").checked;
    const lines = events.filter((e) => fights || e.kind !== "fight").slice(-50).map((e) => el("li", describe(e)));
    list.prepend(...lines.reverse());
    while (list.children.length > 100) list.lastChild.remove();
  }

  select(e) {
    if (!this.state) return;
    const scale = this.info.field.width / this.$("canvas").clientWidth;
    const x = e.offsetX * scale, y = e.offsetY * scale;
    let best = null, distance = 12 * scale;
    for (const [id, ex, ey] of this.state.entities) {
      const d = Math.hypot(ex - x, ey - y);
      if (d < distance) [best, distance] = [id, d];
    }
    this.selected = best;
    this.$(".selected").textContent = "Click an entity.";
    if (best) this.send({ cmd: "inspect", id: best });
  }

  draw(now) {
    if (!this.state || this.root.hidden) return;
    const canvas = this.$("canvas"), ctx = this.ctx;
    const width = Math.round(canvas.clientWidth * devicePixelRatio), height = Math.round(canvas.clientHeight * devicePixelRatio);
    if (canvas.width !== width || canvas.height !== height) Object.assign(canvas, { width, height });
    const scale = width / this.info.field.width;
    ctx.setTransform(scale, 0, 0, scale, 0, 0);
    ctx.clearRect(0, 0, this.info.field.width, this.info.field.height);

    const zone = this.info.field.spawnZone;
    ctx.strokeStyle = "#8b9bad66";
    ctx.lineWidth = 0.4;
    ctx.setLineDash([2, 2]);
    circle(ctx, zone.x, zone.y, zone.r);
    ctx.stroke();
    ctx.setLineDash([]);

    ctx.fillStyle = "#62b872";
    for (const [x, y] of this.state.food) ctx.fillRect(x - 0.6, y - 0.6, 1.2, 1.2);

    const t = Math.min((now - this.since) / BEAT, 1);
    for (const [id, x1, y1, size, energy, aggression] of this.state.entities) {
      const old = this.before.get(id);
      const x = old ? old[1] + (x1 - old[1]) * t : x1, y = old ? old[2] + (y1 - old[2]) * t : y1;
      ctx.globalAlpha = 0.35 + 0.65 * energy;
      ctx.fillStyle = `color-mix(in oklab, #ff8a3c ${Math.round(aggression * 100)}%, #5aa9ff)`;
      circle(ctx, x, y, size);
      ctx.fill();
      ctx.globalAlpha = 1;
      if (id === this.selected) {
        ctx.strokeStyle = "#fff";
        circle(ctx, x, y, size + 1.5);
        ctx.stroke();
      }
    }
  }
}

function circle(ctx, x, y, r) {
  ctx.beginPath();
  ctx.arc(x, y, r, 0, 2 * Math.PI);
}

function describe(e) {
  switch (e.kind) {
    case "spawn": return `${e.tick}: #${e.id} appeared`;
    case "birth": return `${e.tick}: #${e.id} was born to #${e.other}`;
    case "fight": return `${e.tick}: #${e.id} beat #${e.other}`;
    case "death": return `${e.tick}: #${e.id} ${e.other ? `was killed by #${e.other}` : e.cause === "starved" ? "starved" : "died of old age"}`;
  }
}

let fields = [];
let shown = null;

function addField(address) {
  let field = fields.find((f) => f.address === address);
  if (!field) {
    field = new Field(address);
    fields.push(field);
    document.getElementById("fields").append(field.root);
    document.getElementById("tabs").append(field.tab);
  }
  return field;
}

function show(field) {
  shown = field;
  for (const f of fields) {
    f.root.hidden = f !== field;
    f.tab.setAttribute("aria-selected", f === field);
  }
  remember();
}

function removeField(field) {
  const i = fields.indexOf(field);
  field.close();
  fields.splice(i, 1);
  show(fields[i] ?? fields[i - 1]);
}

// The address keeps the list and the open tab, so a reload or a bookmark shows
// the same thing.
function remember() {
  history.replaceState(null, "", `?fields=${fields.map((f) => f.address).join(",")}${shown ? `#${shown.address}` : ""}`);
}

document.getElementById("add").onsubmit = (e) => {
  e.preventDefault();
  show(addField(e.target.elements.address.value.trim().replace(/^https?:\/\//, "").replace(/\/$/, "")));
  e.target.reset();
};

const listed = new URLSearchParams(location.search).get("fields");
const own = async () => (await (await fetch("fields")).json()).map((name) => `${location.host}/${name}`);
(listed ? listed.split(",") : await own()).forEach(addField);
show(fields.find((f) => `#${f.address}` === location.hash) ?? fields[0]);

requestAnimationFrame(function frame(now) {
  for (const field of fields) field.draw(now);
  requestAnimationFrame(frame);
});
