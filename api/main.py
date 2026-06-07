"""ALife API server entrypoint."""

from __future__ import annotations

import logging
from contextlib import asynccontextmanager

import structlog
from fastapi import FastAPI
from fastapi.middleware.cors import CORSMiddleware

from config import settings
from db.mongo import close_client, ensure_indexes
from db.postgres import dispose_engine
from db.redis import close_redis
from routes import auth, entities, leaderboard, lineage, spawn_pools, world, ws
from routes.genome import genome_router, genomes_router
from services import world_service
from services.engine_bridge import bridge
from services.leaderboard_updater import updater

_INSECURE_JWT_DEFAULT = "dev-insecure-change-me"


def _assert_secure_config() -> None:
    """Refuse to boot in production with insecure defaults."""
    if not settings.is_production:
        return
    if settings.jwt_secret == _INSECURE_JWT_DEFAULT:
        raise RuntimeError("JWT_SECRET must be overridden in production")
    if settings.cors_origins == "*":
        raise RuntimeError("CORS_ORIGINS must be an explicit allowlist in production")


def _configure_logging() -> None:
    logging.basicConfig(level=logging.INFO, format="%(message)s")
    structlog.configure(
        processors=[
            structlog.processors.add_log_level,
            structlog.processors.TimeStamper(fmt="iso"),
            structlog.processors.JSONRenderer(),
        ],
        wrapper_class=structlog.make_filtering_bound_logger(logging.INFO),
    )


log = structlog.get_logger(__name__)


@asynccontextmanager
async def lifespan(app: FastAPI):
    _configure_logging()
    _assert_secure_config()
    if settings.enable_background_tasks:
        try:
            await ensure_indexes()
        except Exception:
            log.warning("mongo_index_init_failed", exc_info=True)
        await bridge.start()
        await updater.start()
    log.info("api_started", background=settings.enable_background_tasks)
    try:
        yield
    finally:
        if settings.enable_background_tasks:
            await updater.stop()
            await bridge.stop()
        await close_redis()
        await close_client()
        await dispose_engine()
        log.info("api_stopped")


app = FastAPI(title="ALife API", version="1.0.0", lifespan=lifespan)

# CORS: never combine a wildcard origin with credentials. When an explicit
# allowlist is configured, credentials are enabled for it; the wildcard fallback
# (dev) runs without credentials.
_explicit_origins = settings.cors_origins != "*"
app.add_middleware(
    CORSMiddleware,
    allow_origins=(settings.cors_origins.split(",") if _explicit_origins else ["*"]),
    allow_credentials=_explicit_origins,
    allow_methods=["*"],
    allow_headers=["*"],
)

# Routers
app.include_router(auth.router)
app.include_router(genomes_router)
app.include_router(genome_router)
app.include_router(entities.router)
app.include_router(spawn_pools.router)
app.include_router(world.router)
app.include_router(lineage.router)
app.include_router(leaderboard.router)
app.include_router(ws.router)


@app.get("/health")
async def health() -> dict:
    status = await world_service.get_status()
    return {
        "status": "ok",
        "ws_clients": ws.manager.count,
        "engine_connected": status.engine_connected,
        "world_tick": status.tick,
        "world_running": status.running,
    }
