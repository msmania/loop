// Managed WebSocket connection to /ws with auto-reconnect and typed dispatch.

import { getAccessToken } from "./api";
import type { ServerMessage } from "./types";

type Listener = (msg: ServerMessage) => void;
type StateListener = (state: WsState) => void;

export type WsState = "connecting" | "open" | "closed";

export class WorldSocket {
  private ws: WebSocket | null = null;
  private listeners = new Set<Listener>();
  private stateListeners = new Set<StateListener>();
  private backoff = 500;
  private closedByUser = false;
  private reconnectTimer: number | null = null;
  private lastViewport: [number, number, number, number] | null = null;
  private lastFollow: string | null = null;

  connect() {
    this.closedByUser = false;
    this.open();
  }

  private open() {
    this.setState("connecting");
    const proto = location.protocol === "https:" ? "wss" : "ws";
    const token = getAccessToken();
    const url = `${proto}://${location.host}/ws${token ? `?token=${encodeURIComponent(token)}` : ""}`;
    const ws = new WebSocket(url);
    this.ws = ws;

    ws.onopen = () => {
      this.backoff = 500;
      this.setState("open");
      // Re-apply viewport / follow after reconnect.
      if (this.lastViewport) this.setViewport(...this.lastViewport);
      if (this.lastFollow) this.follow(this.lastFollow);
    };

    ws.onmessage = (ev) => {
      let msg: ServerMessage;
      try {
        msg = JSON.parse(ev.data as string) as ServerMessage;
      } catch {
        return;
      }
      for (const l of this.listeners) l(msg);
    };

    ws.onclose = () => {
      this.setState("closed");
      if (!this.closedByUser) this.scheduleReconnect();
    };

    ws.onerror = () => {
      ws.close();
    };
  }

  private scheduleReconnect() {
    if (this.reconnectTimer != null) return;
    const delay = this.backoff;
    this.backoff = Math.min(this.backoff * 2, 10000);
    this.reconnectTimer = window.setTimeout(() => {
      this.reconnectTimer = null;
      if (!this.closedByUser) this.open();
    }, delay);
  }

  close() {
    this.closedByUser = true;
    if (this.reconnectTimer != null) {
      clearTimeout(this.reconnectTimer);
      this.reconnectTimer = null;
    }
    this.ws?.close();
    this.ws = null;
  }

  private send(obj: unknown) {
    if (this.ws && this.ws.readyState === WebSocket.OPEN) {
      this.ws.send(JSON.stringify(obj));
    }
  }

  setViewport(min_x: number, min_y: number, max_x: number, max_y: number) {
    this.lastViewport = [min_x, min_y, max_x, max_y];
    this.send({ type: "set_viewport", min_x, min_y, max_x, max_y });
  }

  clearViewport() {
    this.lastViewport = null;
  }

  follow(entityId: string) {
    this.lastFollow = entityId;
    this.send({ type: "follow", entity_id: entityId });
  }

  unfollow() {
    this.lastFollow = null;
    this.send({ type: "unfollow" });
  }

  ping() {
    this.send({ type: "ping" });
  }

  subscribe(fn: Listener): () => void {
    this.listeners.add(fn);
    return () => this.listeners.delete(fn);
  }

  onState(fn: StateListener): () => void {
    this.stateListeners.add(fn);
    return () => this.stateListeners.delete(fn);
  }

  private setState(s: WsState) {
    for (const l of this.stateListeners) l(s);
  }
}
