# ALife — top-level developer tasks.
#
# Quick start:
#   make install     # set up backend venv + frontend deps
#   make run         # start infra (Postgres/Mongo/Redis) + API + frontend

PYTHON  ?= python3.12
VENV    := api/.venv
COMPOSE := docker compose -f docker-compose.yml -f docker-compose.dev.yml

# Local dev credentials — must match the API's default DATABASE_URL
# (postgresql+asyncpg://alife:alife@localhost/alife).
export POSTGRES_PASSWORD ?= alife
export JWT_SECRET        ?= dev-insecure-change-me

# Env for running the API locally: point it at the shared engine traits.yaml.
BACKEND_ENV := TRAITS_CONFIG_PATH=../engine/config/traits.yaml

.DEFAULT_GOAL := help

# ---------------------------------------------------------------------------
.PHONY: help
help: ## Show this help
	@grep -E '^[a-zA-Z0-9_-]+:.*?## ' $(MAKEFILE_LIST) \
		| awk 'BEGIN{FS=":.*?## "}{printf "  \033[36m%-16s\033[0m %s\n", $$1, $$2}'

# ---- setup ----------------------------------------------------------------
$(VENV)/bin/uvicorn: api/requirements.txt
	$(PYTHON) -m venv $(VENV)
	$(VENV)/bin/pip install --upgrade pip
	$(VENV)/bin/pip install -r api/requirements.txt

frontend/node_modules: frontend/package.json
	cd frontend && npm install

.PHONY: install install-backend install-frontend
install: install-backend install-frontend ## Install backend + frontend dependencies
install-backend: $(VENV)/bin/uvicorn ## Create the API venv and install deps
install-frontend: frontend/node_modules ## Install frontend node modules

# ---- infrastructure -------------------------------------------------------
.PHONY: infra infra-down migrate
infra: ## Start Postgres/Mongo/Redis (published to localhost) and wait for health
	$(COMPOSE) up -d --wait postgres mongo redis

infra-down: ## Stop the infra containers
	$(COMPOSE) stop postgres mongo redis

migrate: install-backend infra ## Apply Alembic migrations to the local database
	cd api && .venv/bin/alembic upgrade head

# ---- run ------------------------------------------------------------------
.PHONY: run backend frontend
run: install-backend install-frontend infra migrate ## Run API + frontend locally (Ctrl-C stops both)
	@echo "▶ API on http://localhost:8000  ·  frontend on http://localhost:5173"
	@trap 'kill 0' INT TERM EXIT; \
		( cd api && $(BACKEND_ENV) .venv/bin/uvicorn main:app --reload --port 8000 ) & \
		( cd frontend && npm run dev ) & \
		wait

backend: install-backend infra ## Run only the API (uvicorn --reload)
	cd api && $(BACKEND_ENV) .venv/bin/uvicorn main:app --reload --port 8000

frontend: install-frontend ## Run only the frontend dev server
	cd frontend && npm run dev

# ---- docker (full stack) --------------------------------------------------
.PHONY: up down logs
up: ## Build and start the entire stack in Docker (needs .env)
	docker compose up --build -d

down: ## Stop the entire Docker stack
	docker compose down

logs: ## Tail logs from the Docker stack
	docker compose logs -f

# ---- tests / build --------------------------------------------------------
.PHONY: test test-api test-engine build-engine build-frontend
test: test-api test-engine ## Run all tests

test-api: install-backend ## Run the API test suite
	cd api && .venv/bin/python -m pytest -q

test-engine: ## Run the Go engine tests
	cd engine && go test ./...

build-engine: ## Build the Go engine binary
	$(MAKE) -C engine build

build-frontend: install-frontend ## Type-check and build the frontend bundle
	cd frontend && npm run build

# ---- cleanup --------------------------------------------------------------
.PHONY: clean
clean: ## Remove build artifacts, venv, and node_modules
	rm -rf $(VENV) frontend/node_modules frontend/dist engine/build
	find . -type d -name __pycache__ -prune -exec rm -rf {} +
