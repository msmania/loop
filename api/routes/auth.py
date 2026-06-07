"""Authentication routes: register, login, refresh, logout, me."""

from __future__ import annotations

from fastapi import APIRouter, Depends, HTTPException, Request, Response, status
from sqlalchemy import select
from sqlalchemy.ext.asyncio import AsyncSession

from config import settings
from db.postgres import get_session
from middleware.auth import get_current_user
from models.user import User
from schemas.user import TokenResponse, UserLogin, UserOut, UserRegister
from services.auth_service import (
    create_access_token,
    create_refresh_token,
    decode_token,
    hash_password,
    verify_password,
)

router = APIRouter(prefix="/auth", tags=["auth"])


def _set_refresh_cookie(response: Response, user_id: str) -> None:
    response.set_cookie(
        key=settings.refresh_cookie_name,
        value=create_refresh_token(user_id),
        httponly=True,
        samesite="lax",
        secure=settings.cookie_secure,
        max_age=settings.jwt_refresh_expire_days * 24 * 3600,
        path="/auth",
    )


@router.post("/register", response_model=TokenResponse, status_code=status.HTTP_201_CREATED)
async def register(
    body: UserRegister,
    response: Response,
    db: AsyncSession = Depends(get_session),
) -> TokenResponse:
    existing = await db.execute(
        select(User).where(
            (User.email == body.email) | (User.username == body.username)
        )
    )
    found = existing.scalars().first()
    if found is not None:
        if found.email == body.email:
            raise HTTPException(status.HTTP_409_CONFLICT, "email already registered")
        raise HTTPException(status.HTTP_409_CONFLICT, "username already taken")

    user = User(
        username=body.username,
        email=body.email,
        password_hash=hash_password(body.password),
    )
    db.add(user)
    await db.commit()
    await db.refresh(user)

    _set_refresh_cookie(response, str(user.id))
    return TokenResponse(
        access_token=create_access_token(str(user.id), user.is_admin),
        user=UserOut.model_validate(user),
    )


@router.post("/login", response_model=TokenResponse)
async def login(
    body: UserLogin,
    response: Response,
    db: AsyncSession = Depends(get_session),
) -> TokenResponse:
    result = await db.execute(select(User).where(User.email == body.email))
    user = result.scalars().first()
    if user is None or not verify_password(body.password, user.password_hash):
        raise HTTPException(status.HTTP_401_UNAUTHORIZED, "invalid credentials")

    _set_refresh_cookie(response, str(user.id))
    return TokenResponse(
        access_token=create_access_token(str(user.id), user.is_admin),
        user=UserOut.model_validate(user),
    )


@router.post("/refresh")
async def refresh(request: Request, db: AsyncSession = Depends(get_session)) -> dict:
    token = request.cookies.get(settings.refresh_cookie_name)
    if not token:
        raise HTTPException(status.HTTP_401_UNAUTHORIZED, "missing refresh token")
    payload = decode_token(token)
    if payload.get("type") != "refresh":
        raise HTTPException(status.HTTP_401_UNAUTHORIZED, "not a refresh token")
    import uuid as _uuid

    try:
        user = await db.get(User, _uuid.UUID(str(payload.get("sub"))))
    except (ValueError, TypeError):
        user = None
    if user is None:
        raise HTTPException(status.HTTP_401_UNAUTHORIZED, "user not found")
    return {
        "access_token": create_access_token(str(user.id), user.is_admin),
        "token_type": "bearer",
    }


@router.post("/logout")
async def logout(response: Response) -> dict:
    response.delete_cookie(settings.refresh_cookie_name, path="/auth")
    return {"ok": True}


@router.get("/me", response_model=UserOut)
async def me(current: User = Depends(get_current_user)) -> UserOut:
    return UserOut.model_validate(current)
