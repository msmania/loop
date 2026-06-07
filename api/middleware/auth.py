"""JWT bearer authentication dependencies."""

from __future__ import annotations

import uuid

from fastapi import Depends, HTTPException, status
from fastapi.security import HTTPAuthorizationCredentials, HTTPBearer
from sqlalchemy.ext.asyncio import AsyncSession

from db.postgres import get_session
from models.user import User
from services.auth_service import decode_token

_bearer = HTTPBearer(auto_error=False)


def _unauthorized(detail: str = "not authenticated") -> HTTPException:
    return HTTPException(
        status_code=status.HTTP_401_UNAUTHORIZED,
        detail=detail,
        headers={"WWW-Authenticate": "Bearer"},
    )


async def _user_from_token(token: str, db: AsyncSession) -> User:
    payload = decode_token(token)
    if payload.get("type") != "access":
        raise _unauthorized("not an access token")
    sub = payload.get("sub")
    try:
        user_id = uuid.UUID(str(sub))
    except (ValueError, TypeError):
        raise _unauthorized("invalid subject")
    user = await db.get(User, user_id)
    if user is None:
        raise _unauthorized("user not found")
    return user


async def get_current_user(
    credentials: HTTPAuthorizationCredentials | None = Depends(_bearer),
    db: AsyncSession = Depends(get_session),
) -> User:
    if credentials is None:
        raise _unauthorized()
    return await _user_from_token(credentials.credentials, db)


async def require_admin(current: User = Depends(get_current_user)) -> User:
    """Dependency that allows only administrators (DB-backed is_admin flag)."""
    if not current.is_admin:
        raise HTTPException(
            status_code=status.HTTP_403_FORBIDDEN,
            detail="admin privileges required",
        )
    return current
