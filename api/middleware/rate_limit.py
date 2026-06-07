"""Per-IP rate limiting implemented as a FastAPI dependency factory.

Using a dependency (rather than middleware) lets each route apply a different
limit. Counts are tracked in Redis under a per-IP, per-minute bucket key.
"""

from __future__ import annotations

import time
from collections.abc import Callable

from fastapi import Depends, HTTPException, Request, status

from db.redis import get_redis


def rate_limiter(limit: int) -> Callable:
    async def _dependency(request: Request) -> None:
        redis = get_redis()
        ip = request.client.host if request.client else "unknown"
        bucket = int(time.time() // 60)
        key = f"rl:{ip}:{bucket}"
        try:
            count = await redis.incr(key)
            if count == 1:
                await redis.expire(key, 60)
        except Exception:
            # Fail open: do not block requests if Redis is unavailable.
            return
        if count > limit:
            raise HTTPException(
                status_code=status.HTTP_429_TOO_MANY_REQUESTS,
                detail="rate limit exceeded",
                headers={"Retry-After": "60"},
            )

    return Depends(_dependency)
