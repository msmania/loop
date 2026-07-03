import { useEffect, useRef, useState } from "react";
import { WorldSocket } from "@/lib/ws";
import type { WsState } from "@/lib/ws";
import type { EntitySnap, StatsMsg, WsEvent } from "@/lib/types";

export interface LiveStatus {
  tick: number;
  running: boolean;
  tickRate: number;
  count: number;
  world: string;
}

export interface WorldFeed {
  socketRef: React.MutableRefObject<WorldSocket | null>;
  entitiesRef: React.MutableRefObject<Map<string, EntitySnap>>;
  stats: StatsMsg | null;
  status: LiveStatus;
  events: WsEvent[];
  wsState: WsState;
}

const INITIAL_STATUS: LiveStatus = {
  tick: 0,
  running: false,
  tickRate: 0,
  count: 0,
  world: "main",
};

export function useWorldSocket(): WorldFeed {
  const socketRef = useRef<WorldSocket | null>(null);
  const entitiesRef = useRef<Map<string, EntitySnap>>(new Map());
  const [stats, setStats] = useState<StatsMsg | null>(null);
  const [status, setStatus] = useState<LiveStatus>(INITIAL_STATUS);
  const [events, setEvents] = useState<WsEvent[]>([]);
  const [wsState, setWsState] = useState<WsState>("connecting");

  useEffect(() => {
    const socket = new WorldSocket();
    socketRef.current = socket;

    const offState = socket.onState(setWsState);
    const off = socket.subscribe((msg) => {
      switch (msg.type) {
        case "hello":
          setStatus((s) => ({
            ...s,
            world: msg.world,
            tick: msg.tick,
            running: msg.running,
            tickRate: msg.tick_rate,
          }));
          break;
        case "snapshot": {
          const map = entitiesRef.current;
          if (msg.full) map.clear();
          for (const e of msg.entities) map.set(e.id, e);
          if (msg.removed) for (const id of msg.removed) map.delete(id);
          setStatus((s) => ({ ...s, tick: msg.tick, count: msg.count }));
          break;
        }
        case "stats":
          setStats(msg);
          setStatus((s) => ({ ...s, tick: msg.tick, count: msg.alive }));
          break;
        case "status":
          setStatus((s) => ({
            ...s,
            tick: msg.tick,
            running: msg.running,
            tickRate: msg.tick_rate,
            count: msg.entity_count,
          }));
          break;
        case "events":
          if (msg.events.length) {
            setEvents((prev) => [...msg.events, ...prev].slice(0, 60));
          }
          break;
        default:
          break;
      }
    });

    socket.connect();
    return () => {
      off();
      offState();
      socket.close();
      entitiesRef.current.clear();
    };
  }, []);

  return { socketRef, entitiesRef, stats, status, events, wsState };
}
