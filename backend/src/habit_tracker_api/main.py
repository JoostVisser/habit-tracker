from typing import cast

from fastapi import FastAPI, Request
from fastapi.exceptions import RequestValidationError
from pydantic import BaseModel
from scalar_fastapi import add_scalar_reference
from starlette.exceptions import HTTPException
from starlette.responses import JSONResponse

from habit_tracker_api.errors import (
    PROBLEM_MEDIA_TYPE,
    NotFoundError,
    UnprocessableError,
    problem,
)
from habit_tracker_api.routers import habits
from habit_tracker_api.schemas import HabitCreate, HabitRead, HabitUpdate, Problem

type Json = dict[str, object]

app = FastAPI(docs_url=None, redoc_url=None)

# fastapi-cli always prints `/docs`, so Scalar lives there.
_ = add_scalar_reference(app, route="/docs")

app.include_router(habits.router)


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


# Component name -> model, listed by hand: FastAPI may rename a component
# (the same name in two modules, or an `-Output` variant).
EXAMPLE_MODELS: dict[str, type[BaseModel]] = {
    "HabitCreate": HabitCreate,
    "HabitUpdate": HabitUpdate,
    "HabitRead": HabitRead,
}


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
        # FastAPI drops null values from the document; put the examples back as written.
        for name, model in EXAMPLE_MODELS.items():
            components[name]["examples"] = model.model_json_schema(by_alias=True)[
                "examples"
            ]
        app.openapi_schema = schema
    return app.openapi_schema


app.openapi = openapi
