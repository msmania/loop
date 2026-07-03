import { NavLink, Outlet } from "react-router-dom";
import { useAuth } from "@/auth/AuthContext";
import { Button, cx } from "./ui";

const NAV = [
  { to: "/", label: "World", end: true },
  { to: "/genomes", label: "Genome Lab" },
  { to: "/pools", label: "Spawn Pools" },
  { to: "/entities", label: "My Entities" },
  { to: "/leaderboard", label: "Leaderboard" },
];

export function Layout() {
  const { user, logout } = useAuth();

  return (
    <div className="flex h-screen flex-col">
      <header className="flex items-center justify-between border-b border-slate-800 px-4 py-2.5">
        <div className="flex items-center gap-6">
          <div className="flex items-center gap-2">
            <span className="text-lg">🧬</span>
            <span className="font-semibold tracking-tight text-slate-100">ALife</span>
          </div>
          <nav className="flex gap-1">
            {NAV.map((item) => (
              <NavLink
                key={item.to}
                to={item.to}
                end={item.end}
                className={({ isActive }) =>
                  cx(
                    "rounded-md px-3 py-1.5 text-sm transition-colors",
                    isActive
                      ? "bg-slate-800 text-emerald-400"
                      : "text-slate-300 hover:bg-slate-800/60 hover:text-slate-100",
                  )
                }
              >
                {item.label}
              </NavLink>
            ))}
          </nav>
        </div>
        <div className="flex items-center gap-3">
          {user && (
            <span className="text-sm text-slate-400">
              {user.username}
              {user.is_admin && <span className="ml-1 text-amber-400">★</span>}
            </span>
          )}
          <Button variant="ghost" onClick={() => void logout()}>
            Sign out
          </Button>
        </div>
      </header>
      <main className="flex-1 overflow-hidden">
        <Outlet />
      </main>
    </div>
  );
}
