import { useEffect, useRef } from "react";
import type { EntitySnap } from "@/lib/types";
import { DIET_COLORS, WORLD } from "@/lib/types";

interface Props {
  entitiesRef: React.MutableRefObject<Map<string, EntitySnap>>;
  selectedId: string | null;
  onSelect: (id: string | null) => void;
}

const WORLD_W = WORLD.maxX - WORLD.minX;
const WORLD_H = WORLD.maxY - WORLD.minY;

interface Transform {
  scale: number;
  offsetX: number;
  offsetY: number;
}

export function WorldCanvas({ entitiesRef, selectedId, onSelect }: Props) {
  const canvasRef = useRef<HTMLCanvasElement>(null);
  const wrapRef = useRef<HTMLDivElement>(null);
  const transformRef = useRef<Transform>({ scale: 1, offsetX: 0, offsetY: 0 });
  const selectedRef = useRef<string | null>(selectedId);
  selectedRef.current = selectedId;

  // Fit the square world into the available box (letterboxed).
  useEffect(() => {
    const wrap = wrapRef.current;
    const canvas = canvasRef.current;
    if (!wrap || !canvas) return;

    const resize = () => {
      const rect = wrap.getBoundingClientRect();
      const dpr = window.devicePixelRatio || 1;
      canvas.width = Math.floor(rect.width * dpr);
      canvas.height = Math.floor(rect.height * dpr);
      canvas.style.width = `${rect.width}px`;
      canvas.style.height = `${rect.height}px`;
      const size = Math.min(rect.width, rect.height);
      const scale = (size / Math.max(WORLD_W, WORLD_H)) * dpr;
      transformRef.current = {
        scale,
        offsetX: ((rect.width - size) / 2) * dpr,
        offsetY: ((rect.height - size) / 2) * dpr,
      };
    };

    resize();
    const ro = new ResizeObserver(resize);
    ro.observe(wrap);
    return () => ro.disconnect();
  }, []);

  // Render loop.
  useEffect(() => {
    const canvas = canvasRef.current;
    if (!canvas) return;
    const ctx = canvas.getContext("2d");
    if (!ctx) return;
    let raf = 0;

    const draw = () => {
      const { scale, offsetX, offsetY } = transformRef.current;
      const w = canvas.width;
      const h = canvas.height;
      ctx.clearRect(0, 0, w, h);

      // World backdrop + border.
      ctx.fillStyle = "#0b1220";
      ctx.fillRect(offsetX, offsetY, WORLD_W * scale, WORLD_H * scale);
      ctx.strokeStyle = "#1e293b";
      ctx.lineWidth = 1;
      ctx.strokeRect(offsetX, offsetY, WORLD_W * scale, WORLD_H * scale);

      const sel = selectedRef.current;
      for (const e of entitiesRef.current.values()) {
        const px = offsetX + (e.x - WORLD.minX) * scale;
        const py = offsetY + (e.y - WORLD.minY) * scale;
        const r = Math.max(1.5, (e.sz || 0.5) * 3 * (scale / 8));
        const color = DIET_COLORS[e.diet] ?? "#94a3b8";

        ctx.globalAlpha = 0.35 + 0.65 * Math.max(0, Math.min(1, e.e));
        ctx.beginPath();
        ctx.arc(px, py, r, 0, Math.PI * 2);
        ctx.fillStyle = color;
        ctx.fill();
        ctx.globalAlpha = 1;

        // Infectious ring (SEIRD state 2 = Infectious).
        if (e.inf === 2) {
          ctx.beginPath();
          ctx.arc(px, py, r + 2, 0, Math.PI * 2);
          ctx.strokeStyle = "#e879f9";
          ctx.lineWidth = 1.5;
          ctx.stroke();
        }

        if (sel && e.id === sel) {
          ctx.beginPath();
          ctx.arc(px, py, r + 4, 0, Math.PI * 2);
          ctx.strokeStyle = "#ffffff";
          ctx.lineWidth = 2;
          ctx.stroke();
        }
      }
      raf = requestAnimationFrame(draw);
    };
    raf = requestAnimationFrame(draw);
    return () => cancelAnimationFrame(raf);
  }, [entitiesRef]);

  // Click to select nearest entity.
  function handleClick(ev: React.MouseEvent<HTMLCanvasElement>) {
    const canvas = canvasRef.current;
    if (!canvas) return;
    const dpr = window.devicePixelRatio || 1;
    const rect = canvas.getBoundingClientRect();
    const cx = (ev.clientX - rect.left) * dpr;
    const cy = (ev.clientY - rect.top) * dpr;
    const { scale, offsetX, offsetY } = transformRef.current;

    let best: string | null = null;
    let bestDist = Infinity;
    for (const e of entitiesRef.current.values()) {
      const px = offsetX + (e.x - WORLD.minX) * scale;
      const py = offsetY + (e.y - WORLD.minY) * scale;
      const d = (px - cx) ** 2 + (py - cy) ** 2;
      if (d < bestDist) {
        bestDist = d;
        best = e.id;
      }
    }
    const threshold = (12 * dpr) ** 2;
    onSelect(bestDist <= threshold ? best : null);
  }

  return (
    <div ref={wrapRef} className="relative h-full w-full">
      <canvas
        ref={canvasRef}
        onClick={handleClick}
        className="h-full w-full cursor-crosshair"
      />
    </div>
  );
}
