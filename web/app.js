// Shows one or more fields. The page connects to the ones listed in
// ?fields=host:port/name,host:port/name, or to all of the server it came from.
// Without a name, it is the server's first field.
// In the second case the page also follows changes to the server's fields, and
// can make them if the server allows it.
// Each has a tab. Fields in the background stay connected but are not drawn.

const ACTIONS = ["wandering", "going for food", "going for a mate", "hunting", "fleeing"];
const SPEEDS = [1, 5, 20, 50];
const BEAT = 100; // ms between states, as in server.go

import { openEditor } from "./editor.js";

// Amino acids by how they stick to each other: see docs/genome.md.
const KINDS = [["oily", "avoids water", "ACFILMV"], ["plus", "charge +", "KR"], ["minus", "charge −", "DE"], ["other", "other", "GHNPQSTWY"]];
const kindOf = (letter) => KINDS.find(([, , letters]) => letters.includes(letter))[0];

const el = (tag, text, className = "") => Object.assign(document.createElement(tag), { textContent: text, className });

class Field {
  constructor(address) {
    this.address = address;
    this.root = document.getElementById("field").content.firstElementChild.cloneNode(true);
    this.$ = (selector) => this.root.querySelector(selector);
    this.ctx = this.$("canvas").getContext("2d");
    this.selected = null; // ID of the entity to follow, while it lives
    this.viewed = null; // what the viewer shows, dead or alive
    this.tab = el("button", "");
    this.tab.append(el("span", ""), el("small", ""));
    this.tab.setAttribute("role", "tab");
    this.tab.onclick = () => show(this);
    this.name = address;
    this.label("…");

    this.$(".play").onclick = () => this.send({ cmd: this.state?.paused ? "play" : "pause" });
    this.$(".reset").onclick = () => this.send({ cmd: "reset" });
    this.$(".spawn").onsubmit = (e) => {
      e.preventDefault();
      const f = e.target.elements;
      this.send({ cmd: "spawn", count: f.count.valueAsNumber, genome: f.genome.value.trim() });
    };
    this.$(".import").onclick = () => this.$(".file").click();
    this.$(".file").onchange = (e) => this.import(e.target);
    for (const speed of SPEEDS) {
      const b = el("button", `${speed}×`);
      b.onclick = () => this.send({ cmd: "speed", speed });
      this.$(".speeds").append(b);
    }
    this.$(".typical").onclick = () => {
      this.selected = this.state.typical;
      this.send({ cmd: "inspect", id: this.selected });
    };
    this.$(".close").onclick = () => this.closeViewer();
    movable(this.$(".viewer"), this.$(".handle"));
    this.$("canvas").onclick = (e) => this.select(e);
    this.$(".edit").hidden = !server?.editable;
    this.$(".edit").onclick = () => this.info && edit(this.info.field, false);
    this.timer = setInterval(() => this.selected && this.send({ cmd: "inspect", id: this.selected }), 500);
    this.connect();
  }

  connect() {
    this.status("connecting…");
    const scheme = location.protocol === "https:" ? "wss" : "ws";
    const [host, name] = this.address.split("/");
    this.socket = new WebSocket(`${scheme}://${host}/ws${name ? `/${name}` : ""}`);
    this.socket.onmessage = (e) => this.receive(JSON.parse(e.data));
    this.socket.onclose = () => {
      if (this.removed) return;
      this.status("not connected, retrying…");
      this.label("offline");
      setTimeout(() => this.removed || this.connect(), 2000);
    };
  }

  remove() {
    this.removed = true;
    clearInterval(this.timer);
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

  // The exported file says much more, but only genomes mean the same everywhere.
  async import(input) {
    const file = input.files[0];
    input.value = ""; // so that the same file can be chosen again
    if (!file) return;
    let genomes;
    try {
      genomes = JSON.parse(await file.text()).entities.map((e) => String(e.genome));
    } catch {
      alert(`${file.name} is not an exported field.`);
      return;
    }
    this.send({ cmd: "import", genomes });
  }

  status(text) { this.$(".status").textContent = text; }

  receive(msg) {
    if (msg.type === "hello") {
      this.info = msg;
      this.name = msg.field.name;
      this.$(".export").href = `//${this.address.split("/")[0]}/fields/${this.name}/export`;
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
      this.showEnd("From before this field started again.");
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
    const rows = [["Alive", alive], ["Generation, alive and highest", state.generation], ["Births", state.births]];
    for (const cause of ["starved", "killed", "old age"]) rows.push([`Deaths, ${cause}`, state.deaths[cause] ?? 0]);
    this.$(".stats").replaceChildren(...rows.flatMap(([k, v]) => [el("dt", k), el("dd", v.toLocaleString())]));
    if (alive) this.showTraits(this.$(".mean"), state.meanTraits);
    this.$(".typical").hidden = !alive;
    this.$(".typical").textContent = `Most typical: #${state.typical}`;
    this.showEvents(state.events ?? []);
    const death = state.events?.find((e) => e.kind === "death" && e.id === this.viewed?.id);
    if (death) {
      Object.assign(this.viewed, { age: death.age ?? 0, children: death.children ?? 0 });
      this.showEnd(`${fate(death)} at tick ${death.tick.toLocaleString()}.`);
    }
  }

  showTraits(box, traits) {
    box.replaceChildren(...this.info.traits.map((trait, i) => {
      const row = el("div", "", "trait");
      const track = el("div", ""), fill = el("i", "");
      fill.style.width = `${(100 * (traits[i] - trait.min)) / (trait.max - trait.min)}%`;
      track.append(fill);
      row.title = trait.help;
      row.append(el("span", trait.name), track, el("b", traits[i].toFixed(2)));
      return row;
    }));
  }

  // Shows both strands twice: as a map drawn to scale, and as letters. A gene
  // is one or more exons with introns between them. Pointing at any piece of it
  // lights up all of them, in both places. Clicking shows its protein.
  showGenome(box, protein, genome, genes) {
    const strands = genome.split("/");
    const longest = Math.max(...strands.map((s) => s.length), 1);
    const code = el("code", "");
    const maps = genes.map((list, n) => {
      const text = strands[n] ?? strands[0];
      const map = el("div", "", "strand");
      const line = el("s", "");
      line.style.width = `${(100 * text.length) / longest}%`;
      map.append(line);
      const pieces = (list ?? []).flatMap((gene, i) => this.pieces(gene, `${n % strands.length}.${i}`));
      for (const { kind, from, to, id, title } of pieces) {
        const part = Object.assign(el("i", "", kind), { title });
        part.dataset.gene = id;
        part.style.left = `${(100 * from) / longest}%`;
        part.style.width = `${(100 * (to - from)) / longest}%`;
        map.append(part);
      }
      if (n >= strands.length) return map; // equal strands are written once
      if (n > 0) code.append("/");
      let at = 0;
      for (const { kind, from, to, id, title } of pieces) {
        const part = Object.assign(el("span", text.slice(from, to), kind), { title });
        part.dataset.gene = id;
        code.append(text.slice(at, from), part);
        at = to;
      }
      code.append(text.slice(at));
      return map;
    });
    const legend = el("p", "", "legend");
    for (const [kind, name] of [["exon", "exon, translated"], ["intron", "intron, cut out"], ["", "between genes"]]) {
      const item = el("span", "");
      item.append(el("i", "", kind), name);
      legend.append(item);
    }
    box.replaceChildren(...maps, legend, code);
    protein.replaceChildren();

    const byId = new Map(genes.flatMap((list, n) => (list ?? []).map((gene, i) => [`${n % strands.length}.${i}`, gene])));
    const choose = (id) => {
      box.querySelectorAll(".chosen").forEach((part) => part.classList.remove("chosen"));
      all(id).forEach((part) => part.classList.add("chosen"));
      this.showProtein(protein, byId.get(id));
    };
    const all = (id) => box.querySelectorAll(`[data-gene="${id}"]`);
    box.onmouseover = (e) => {
      box.querySelectorAll(".lit").forEach((part) => part.classList.remove("lit"));
      if (e.target.dataset.gene) all(e.target.dataset.gene).forEach((part) => part.classList.add("lit"));
    };
    box.onmouseleave = () => box.querySelectorAll(".lit").forEach((part) => part.classList.remove("lit"));
    maps.forEach((map) => map.onclick = (e) => {
      const id = e.target.dataset.gene;
      if (!id) return;
      choose(id);
      code.scrollTop += code.querySelector(`[data-gene="${id}"]`).getBoundingClientRect().top - code.getBoundingClientRect().top;
    });
    // Start with the gene that does the most.
    const power = ([, gene]) => Math.max(...gene.fold.effect.map(Math.abs));
    const strongest = [...byId].reduce((a, b) => (a && power(a) >= power(b) ? a : b), null);
    if (strongest) choose(strongest[0]);
  }

  // effects lists what a protein does, the strongest first.
  effects({ effect }) {
    return effect.map((v, i) => [v, this.info.traits[i].name]).filter(([v]) => Math.abs(v) >= 0.1)
      .sort(([a], [b]) => Math.abs(b) - Math.abs(a))
      .map(([v, name]) => `${name} ${v > 0 ? "+" : "−"}${Math.abs(v).toFixed(1)}`).join(", ") || "almost no effect";
  }

  // showProtein draws the folded chain, one cell for each amino acid.
  showProtein(box, { protein, fold }) {
    const { cells, pocket, stability } = fold;
    const working = stability > 0;
    const shown = working ? [...cells, pocket] : cells;
    const xs = shown.map(([x]) => x), ys = shown.map(([, y]) => y);
    const left = Math.min(...xs) - 1, top = Math.min(...ys) - 1;
    const width = Math.max(...xs) - left + 1, height = Math.max(...ys) - top + 1;
    const svg = (tag, attributes, text = "") => {
      const e = document.createElementNS("http://www.w3.org/2000/svg", tag);
      for (const [k, v] of Object.entries(attributes)) e.setAttribute(k, v);
      e.textContent = text;
      return e;
    };
    const picture = svg("svg", { viewBox: `${left} ${top} ${width} ${height}`, role: "img", "aria-label": "The folded protein" });
    picture.style.width = `${width * 20}px`;
    picture.append(svg("polyline", { points: cells.map((c) => c.join()).join(" ") }));
    cells.forEach(([x, y], i) => {
      const near = working && Math.max(Math.abs(x - pocket[0]), Math.abs(y - pocket[1])) === 1;
      picture.append(svg("circle", { cx: x, cy: y, r: 0.4, class: kindOf(protein[i]) + (near ? " near" : "") }), svg("text", { x, y }, protein[i]));
    });
    if (working) picture.append(svg("circle", { cx: pocket[0], cy: pocket[1], r: 0.3, class: "pocket" }));

    const legend = el("p", "", "legend");
    for (const [kind, name] of [...KINDS, ["pocket", "pocket"]]) {
      const item = el("span", "");
      item.append(el("i", "", kind), name);
      legend.append(item);
    }
    const state = cells.length < protein.length ? "stuck while folding, so it does nothing" : `${Math.round(100 * stability)}% stable`;
    box.replaceChildren(el("h3", "Protein of the chosen gene"), picture, legend,
      el("p", `${protein.length} amino acid${protein.length === 1 ? "" : "s"}, ${state}. Effect: ${this.effects(fold)}.`));
  }

  // pieces splits a gene into its exons and introns, in order.
  pieces(gene, id) {
    const cut = gene.introns.reduce((sum, [from, to]) => sum + to - from, 0);
    const length = gene.end - gene.start, count = gene.introns.length;
    const about = `Gene of ${length} letters` +
      (count ? `, ${length - cut} translated, ${count} intron${count > 1 ? "s" : ""}` : "") +
      `\n${this.effects(gene.fold)}`;
    const pieces = [];
    let at = gene.start;
    const exon = (to) => to > at && pieces.push({ kind: "exon", from: at, to, id, title: about });
    for (const [from, to] of gene.introns) {
      exon(from);
      pieces.push({ kind: "intron", from, to, id, title: `Intron of ${to - from} letters, cut out of:\n${about}` });
      at = to;
    }
    exon(gene.end);
    return pieces;
  }

  showEntity(e) {
    const isNew = this.viewed?.id !== e.id || this.viewed.ended;
    if (!e.alive) {
      if (isNew) this.selected = null;
      else this.showEnd("Died."); // the event says how, if it comes later
      return;
    }
    // After a reset another entity can have the same ID.
    if (!isNew && e.genome !== this.viewed.genome) return;
    this.viewed = e;
    this.$(".fate").textContent = "";
    this.showFacts();
    if (!isNew) return; // the rest never changes; leave a text selection alone
    this.$(".viewer h2").textContent = `#${e.id}`;
    this.showTraits(this.$(".traits"), e.traits);
    this.showGenome(this.$(".genome"), this.$(".protein"), e.genome, e.genes);
    if (!this.$(".viewer").open) this.$(".viewer").show();
  }

  showFacts() {
    const e = this.viewed;
    const from = e.parents[0] ? `Child of #${e.parents[0]} and #${e.parents[1]}` : "Spawned";
    const now = `${ACTIONS[e.action]}, energy ${Math.round(e.energy)} of ${Math.round(e.capacity)}, `;
    this.$(".facts").textContent = `${from}, generation ${e.generation}, ${e.ended ? "" : now}age ${e.age}, ` +
      `${e.children} ${e.children === 1 ? "child" : "children"}.`;
  }

  // showEnd stops following the entity in the viewer, but leaves it open.
  showEnd(text) {
    this.selected = null;
    if (!this.viewed) return;
    this.viewed.ended = true;
    this.$(".fate").textContent = text;
    this.showFacts();
  }

  closeViewer() {
    this.$(".viewer").close();
    this.selected = this.viewed = null;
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
    if (!best) return;
    this.selected = best;
    this.send({ cmd: "inspect", id: best });
  }

  draw(now) {
    if (!this.state || this.root.hidden) return;
    const canvas = this.$("canvas"), ctx = this.ctx;
    const width = Math.round(canvas.clientWidth * devicePixelRatio), height = Math.round(canvas.clientHeight * devicePixelRatio);
    if (canvas.width !== width || canvas.height !== height) Object.assign(canvas, { width, height });
    const scale = width / this.info.field.width;
    ctx.setTransform(scale, 0, 0, scale, 0, 0);
    ctx.clearRect(0, 0, this.info.field.width, this.info.field.height);

    const zone = this.info.field.spawn_zone;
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
    case "death": return `${e.tick}: #${e.id} ${fate(e).toLowerCase()}`;
  }
}

function fate(death) {
  if (death.other) return `Was killed by #${death.other}`;
  return death.cause === "starved" ? "Starved" : "Died of old age";
}

// movable lets the handle drag a box around, but not out of the window.
function movable(box, handle) {
  const place = (x, y) => {
    box.style.left = `${Math.max(0, Math.min(x, innerWidth - box.offsetWidth))}px`;
    box.style.top = `${Math.max(0, Math.min(y, innerHeight - box.offsetHeight))}px`;
    box.style.right = box.style.bottom = "auto";
  };
  handle.onpointerdown = (e) => {
    if (e.target.closest("button")) return;
    const { left, top } = box.getBoundingClientRect();
    const dx = e.clientX - left, dy = e.clientY - top;
    handle.setPointerCapture(e.pointerId);
    handle.onpointermove = (e) => place(e.clientX - dx, e.clientY - dy);
    handle.onlostpointercapture = () => (handle.onpointermove = null);
  };
  addEventListener("resize", () => {
    if (box.open && box.style.left) place(box.offsetLeft, box.offsetTop);
  });
}

const listed = new URLSearchParams(location.search).get("fields");
let server = null; // what this server says about its fields, unless others are listed
let fields = [];
let shown = null;

const add = el("button", "+ Add field", "add");
add.onclick = () => edit(shown?.info?.field ?? server.default, true);

// setFields makes the page show exactly these, in this order.
function setFields(addresses) {
  for (const f of fields) if (!addresses.includes(f.address)) f.remove();
  fields = addresses.map((a) => fields.find((f) => f.address === a) ?? new Field(a));
  // Move nothing that is in place already: it would lose the focus.
  fields.forEach((f, i) => {
    const tabs = document.getElementById("tabs"), panels = document.getElementById("fields");
    if (tabs.children[i] !== f.tab) tabs.insertBefore(f.tab, tabs.children[i] ?? null);
    if (panels.children[i] !== f.root) panels.insertBefore(f.root, panels.children[i] ?? null);
  });
  document.getElementById("none").hidden = fields.length > 0;
  if (!fields.includes(shown)) show(fields.find((f) => `#${f.address}` === location.hash) ?? fields[0]);
}

async function sync() {
  const response = await fetch("fields");
  if (!response.ok) throw new Error(response.statusText);
  server = await response.json();
  setFields(server.names.map((name) => `${location.host}/${name}`));
  if (server.editable && !add.isConnected) document.getElementById("tabs").after(add);
}

// edit opens the form, and afterwards shows the field it saved.
async function edit(config, isNew) {
  const name = await openEditor(server, config, isNew);
  if (!name) return;
  await sync();
  const saved = fields.find((f) => f.address === `${location.host}/${name}`);
  if (saved) show(saved);
}

if (listed) {
  setFields(listed.split(","));
} else {
  await sync();
  // Notice fields that someone else added or deleted.
  setInterval(() => document.hidden || sync().catch(() => {}), 5000);
}

addEventListener("keydown", (e) => {
  if (e.key === "Escape" && !document.getElementById("editor").open) shown?.closeViewer();
});

function show(field) {
  shown = field;
  for (const f of fields) {
    f.root.hidden = f !== field;
    f.tab.setAttribute("aria-selected", f === field);
  }
  // Keep the open tab in the address, so a reload or a bookmark shows it.
  if (field) history.replaceState(null, "", `#${field.address}`);
}

requestAnimationFrame(function frame(now) {
  for (const field of fields) field.draw(now);
  requestAnimationFrame(frame);
});
