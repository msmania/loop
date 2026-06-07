"""Application configuration loaded from environment variables.

All settings have sensible development defaults so the app and test suite can be
imported without a fully provisioned environment. Production deployments are
expected to override the connection strings and ``jwt_secret`` via env vars.
"""

from __future__ import annotations

from functools import lru_cache

from pydantic_settings import BaseSettings, SettingsConfigDict


class Settings(BaseSettings):
    model_config = SettingsConfigDict(env_file=".env", extra="ignore")

    # ---- Postgres ----
    database_url: str = "postgresql+asyncpg://alife:alife@localhost/alife"

    # ---- MongoDB ----
    mongo_url: str = "mongodb://localhost:27017"
    mongo_db: str = "alife"

    # ---- Redis ----
    redis_url: str = "redis://localhost:6379"

    # ---- JWT ----
    jwt_secret: str = "dev-insecure-change-me"
    jwt_algorithm: str = "HS256"
    jwt_access_expire_minutes: int = 60
    jwt_refresh_expire_days: int = 7

    # ---- Engine bridge (Redis channels are namespaced by world id) ----
    world_id: str = "main"
    world_max_entities: int = 5000  # global living-population ceiling (mirror engine)

    # ---- Spawn-pool anti-flood limits (per user) ----
    max_pools_per_user: int = 10
    max_pool_rate_per_tick: float = 2.0
    max_pool_cap: int = 1000

    # ---- Rate limits (requests per minute per IP) ----
    rate_limit_default: int = 60
    rate_limit_place: int = 10
    rate_limit_command: int = 30  # world-control / spawn-pool mutating endpoints

    # ---- Genome format (variable-length tag-based; must match the Go engine) ----
    genome_version: int = 1       # header version byte
    genome_max_genes: int = 64    # cap on gene count per strand
    genome_max_bytes: int = 4096  # cap on serialized strand size
    max_dominant_lethals: int = 1

    # ---- Traits config (shared with the Go engine via mounted volume) ----
    traits_config_path: str = "config/traits.yaml"

    # ---- World bounds (must match engine rules.yaml world width/height) ----
    world_width: float = 80.0
    world_height: float = 80.0

    # ---- Environment / security ----
    env: str = "development"  # "production" enables strict secret/CORS checks
    refresh_cookie_name: str = "alife_refresh"
    cookie_secure: bool = True
    cors_origins: str = "*"
    enable_background_tasks: bool = True

    # ---- Engine channel/key names (namespaced by world_id; mirror wire.ChannelsFor) ----
    @property
    def _chan_prefix(self) -> str:
        return f"engine:world:{self.world_id}"

    @property
    def snapshot_channel(self) -> str:
        return f"{self._chan_prefix}:snapshot"

    @property
    def stats_channel(self) -> str:
        return f"{self._chan_prefix}:stats"

    @property
    def events_channel(self) -> str:
        return f"{self._chan_prefix}:events"

    @property
    def status_channel(self) -> str:
        return f"{self._chan_prefix}:status"

    @property
    def commands_channel(self) -> str:
        return f"{self._chan_prefix}:commands"

    @property
    def current_tick_key(self) -> str:
        return f"{self._chan_prefix}:current_tick"

    @property
    def status_state_key(self) -> str:
        return f"{self._chan_prefix}:status:state"

    @property
    def snapshot_latest_key(self) -> str:
        return f"{self._chan_prefix}:snapshot:latest"

    @property
    def is_production(self) -> bool:
        return self.env.lower() == "production"


@lru_cache
def get_settings() -> Settings:
    return Settings()


settings = get_settings()
