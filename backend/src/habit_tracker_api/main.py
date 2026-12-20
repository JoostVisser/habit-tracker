from typing import cast

from fastapi import APIRouter, Depends, FastAPI, Request
from fastapi.exceptions import RequestValidationError
from scalar_fastapi import add_scalar_reference
from starlette.exceptions import HTTPException
from starlette.responses import JSONResponse

from habit_tracker_api.check_ins import router as check_ins
from habit_tracker_api.detail import router as detail
from habit_tracker_api.device.auth import require_device
from habit_tracker_api.errors import (
    PROBLEM_MEDIA_TYPE,
    NotFoundError,
    UnauthorizedError,
    UnprocessableError,
    problem,
)
from habit_tracker_api.habits import router as habits
from habit_tracker_api.overview import router as overview
from habit_tracker_api.schemas import Problem

type Json = dict[str, object]

app = FastAPI(
    docs_url=None,
    redoc_url=None,
    description=(
        "Examples leave out fields whose value is null. The schemas show which fields "
        "can be null, and a real response includes them."
    ),
)

# fastapi-cli always prints `/docs`, so Scalar lives there.
_ = add_scalar_reference(app, route="/docs")

# All endpoints that require authorization.
auth_router = APIRouter(
    dependencies=[Depends(require_device)],
    responses={401: {"description": "Missing, unknown or revoked device token."}},
)

auth_router.include_router(habits.router)
auth_router.include_router(check_ins.router)
auth_router.include_router(overview.router)
auth_router.include_router(detail.router)

app.include_router(auth_router)


# Open, like /docs: for health checks by the server, the Pi or a monitor. No database.
@app.get("/health", include_in_schema=False)
async def health() -> dict[str, str]:
    return {"status": "ok"}


@app.exception_handler(UnauthorizedError)
async def unauthorized(_request: Request, exc: UnauthorizedError) -> JSONResponse:
    return problem(401, str(exc), headers={"WWW-Authenticate": "Bearer"})


@app.exception_handler(NotFoundError)
async def not_found(_request: Request, exc: NotFoundError) -> JSONResponse:
    return problem(404, str(exc))


@app.exception_handler(UnprocessableError)
async def unprocessable(_request: Request, exc: UnprocessableError) -> JSONResponse:
    return problem(422, str(exc))


GENERIC_DETAIL = "The request could not be completed."


@app.exception_handler(HTTPException)
async def http_error(_request: Request, exc: HTTPException) -> JSONResponse:
    """FastAPI's own errors: unknown routes, wrong methods, `raise HTTPException`."""
    # Starlette types detail as str, but FastAPI's HTTPException takes any value,
    # and a dict or list would show as a Python repr.
    raw = cast(object, exc.detail)
    detail = raw if isinstance(raw, str) else GENERIC_DETAIL
    return problem(exc.status_code, detail, headers=dict(exc.headers or {}))


@app.exception_handler(RequestValidationError)
async def validation_error(
    _request: Request, exc: RequestValidationError
) -> JSONResponse:
    # Only where and what: `input` and `ctx` would echo the request back.
    errors = [
        {key: cast(Json, error)[key] for key in ("loc", "msg", "type")}
        for error in cast(list[object], exc.errors())
    ]
    return problem(422, "Request validation failed.", errors=errors)


@app.exception_handler(Exception)
async def server_error(_request: Request, _exc: Exception) -> JSONResponse:
    """Anything unhandled: a 500 that gives nothing away (the error still reaches the log)."""
    return problem(500, "Something went wrong on the server.")


def openapi() -> Json:
    """The OpenAPI schema, with every error response documented as a `Problem`."""
    if app.openapi_schema is None:
        schema = FastAPI.openapi(app)
        paths = cast(dict[str, dict[str, Json]], schema["paths"])
        problem_content = {
            PROBLEM_MEDIA_TYPE: {"schema": {"$ref": "#/components/schemas/Problem"}}
        }
        for operations in paths.values():
            for operation in operations.values():
                responses = cast(dict[str, Json], operation.get("responses", {}))
                for code, response in responses.items():
                    if code.startswith(("4", "5")):
                        response["content"] = problem_content
        components = cast(dict[str, Json], cast(Json, schema["components"])["schemas"])
        components["Problem"] = Problem.model_json_schema()
        for unused in ("HTTPValidationError", "ValidationError"):
            _ = components.pop(unused, None)
        app.openapi_schema = schema
    return app.openapi_schema


app.openapi = openapi
