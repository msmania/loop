// The form that adds, changes and deletes a field.

const dialog = document.getElementById("editor");
const form = dialog.querySelector("form");
const $ = (selector) => dialog.querySelector(selector);
let password = ""; // kept until the page is closed

const el = (tag, props = {}, ...children) => {
  const e = Object.assign(document.createElement(tag), props);
  e.append(...children);
  return e;
};
const numberInput = (value, props) => el("input", { type: "number", step: "any", required: true, ...props, value });

// openEditor shows the settings in config. It resolves to the name of the field
// that was saved or deleted, or to null if nothing changed.
export function openEditor(server, config, isNew) {
  $("#editor-title").textContent = isNew ? "Add a field" : `Edit ${config.name}`;
  $("p.hint").textContent = isNew
    ? `Starts with the settings of “${config.name}”.`
    : "Saving starts this field again from tick 0, for everyone watching it.";
  $(".save").textContent = isNew ? "Add field" : "Save and restart";
  $(".delete").hidden = isNew;
  $(".error").textContent = "";
  const name = form.elements.namedItem("name");
  name.value = isNew ? "" : config.name;
  $(".name").hidden = name.disabled = !isNew;
  $(".password").hidden = !server.password;
  form.elements.namedItem("password").value = password;

  // One input for each setting, under the name of its section.
  $(".numbers").replaceChildren();
  const inputs = {};
  let section = "";
  for (const { key, min, max, integer, help } of server.settings) {
    const [group, label] = key.includes(".") ? key.split(".") : ["field", key];
    if (group !== section) $(".numbers").append(el("h3", { textContent: (section = group) }));
    const value = key.split(".").reduce((c, part) => c[part], config);
    inputs[key] = numberInput(value, { min, max, step: integer ? 1 : "any" });
    const text = el("span", { textContent: label.replaceAll("_", " ") }, el("small", { textContent: help }));
    $(".numbers").append(el("label", { className: "number" }, text, inputs[key]));
  }

  const zoneInputs = (zone, what) => ["x", "y", "r"].map((k) => {
    const input = numberInput(zone[k], { min: 0 });
    input.setAttribute("aria-label", `${what} ${k}`);
    return input;
  });
  const readZone = (row) => {
    const [x, y, r] = [...row.querySelectorAll("input")].map((i) => i.valueAsNumber);
    return { x, y, r };
  };
  const addPatch = (zone) => {
    const remove = el("button", { type: "button", textContent: "×", title: "Remove patch" });
    const row = el("div", { className: "zone-row" },
      el("span", {}, el("i", { className: "food" }), "food"), ...zoneInputs(zone, "food patch"), remove);
    remove.onclick = () => { row.remove(); preview(); };
    $(".patches").append(row);
  };
  $(".spawn-zone").replaceChildren($(".spawn-zone span"), ...zoneInputs(config.spawn_zone, "spawn zone"));
  $(".patches").replaceChildren();
  (config.food.patches ?? []).forEach(addPatch);
  $(".add-patch").onclick = () => {
    const w = inputs.width.valueAsNumber || 0, h = inputs.height.valueAsNumber || 0;
    addPatch({ x: w / 2, y: h / 2, r: Math.min(w, h) / 8 });
    preview();
  };

  const read = () => {
    const c = { name: name.value, spawn_zone: readZone($(".spawn-zone")) };
    for (const [key, input] of Object.entries(inputs)) {
      const [a, b] = key.split(".");
      if (b) (c[a] ??= {})[b] = input.valueAsNumber;
      else c[a] = input.valueAsNumber;
    }
    c.food.patches = [...$(".patches").children].map(readZone);
    return c;
  };

  function preview() {
    const c = read();
    if (!(c.width > 0 && c.height > 0)) return;
    const circle = (z, attributes) => {
      const e = document.createElementNS("http://www.w3.org/2000/svg", "circle");
      const all = { cx: z.x || 0, cy: z.y || 0, r: Math.max(z.r || 0, 0), ...attributes };
      for (const [k, v] of Object.entries(all)) e.setAttribute(k, v);
      return e;
    };
    const unit = Math.max(c.width, c.height) / 200;
    const svg = $("svg");
    svg.setAttribute("viewBox", `0 0 ${c.width} ${c.height}`);
    svg.style.aspectRatio = `${c.width} / ${c.height}`;
    svg.style.backgroundColor = c.food.patches.length ? "" : "#1b3324"; // food everywhere
    svg.replaceChildren(
      ...c.food.patches.map((z) => circle(z, { fill: "#62b87266", stroke: "#62b872", "stroke-width": unit })),
      circle(c.spawn_zone, { fill: "none", stroke: "#8b9bad", "stroke-width": unit, "stroke-dasharray": 4 * unit }));
  }
  form.oninput = preview;
  preview();

  return new Promise((resolve) => {
    const request = async (method, path, body) => {
      password = form.elements.namedItem("password").value;
      const headers = { "Content-Type": "application/json" };
      // Escaped, because a header cannot hold every character.
      if (server.password) headers.Authorization = `Bearer ${encodeURIComponent(password)}`;
      const buttons = form.querySelectorAll(".save, .delete");
      buttons.forEach((b) => (b.disabled = true));
      try {
        const response = await fetch(path, { method, headers, body: body && JSON.stringify(body) });
        if (!response.ok) throw new Error((await response.text()).trim());
        finish(body?.name ?? config.name);
      } catch (e) {
        $(".error").textContent = `Not saved: ${e.message}`;
      } finally {
        buttons.forEach((b) => (b.disabled = false));
      }
    };
    const finish = (result) => {
      resolve(result);
      dialog.close();
    };
    form.onsubmit = (e) => {
      e.preventDefault();
      const c = read();
      if (isNew) request("POST", "fields", c);
      else request("PUT", `fields/${c.name}`, c);
    };
    $(".delete").onclick = () => {
      if (confirm(`Delete ${config.name} and its settings? This cannot be undone.`)) request("DELETE", `fields/${config.name}`);
    };
    $(".cancel").onclick = () => finish(null);
    dialog.onclose = () => resolve(null); // Escape; ignored after finish
    dialog.showModal();
  });
}
