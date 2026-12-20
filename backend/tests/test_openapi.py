from typing import cast

from fastapi.testclient import TestClient
from pydantic import BaseModel, TypeAdapter

from habit_tracker_api.check_ins.schemas import CheckInRead, CheckInUpdate
from habit_tracker_api.detail.schemas import DetailHabit, DetailStats, HabitDetail
from habit_tracker_api.habits.schemas import HabitCreate, HabitRead, HabitUpdate
from habit_tracker_api.main import app
from habit_tracker_api.overview.schemas import HabitOverview, Overview

type Json = dict[str, object]


def test_docs_page_is_scalar(client: TestClient) -> None:
    response = client.get("/docs")

    assert response.status_code == 200
    assert "scalar" in response.text.lower()


def test_schema_examples_are_valid() -> None:
    """Each example in the served spec, with the null fields it leaves out put back."""
    schemas = cast(dict[str, Json], cast(Json, app.openapi()["components"])["schemas"])
    models: list[type[BaseModel]] = [
        HabitCreate,
        HabitUpdate,
        HabitRead,
        CheckInUpdate,
        CheckInRead,
        HabitOverview,
        Overview,
        DetailHabit,
        DetailStats,
        HabitDetail,
    ]
    for model in models:
        schema = schemas[model.__name__]
        examples = cast(list[Json], schema["examples"])
        assert examples, model.__name__
        for example in examples:
            _ = model.model_validate(_with_nulls(schemas, schema, example))


def _with_nulls(schemas: dict[str, Json], schema: Json, example: Json) -> Json:
    """The example with the null fields it leaves out put back, in nested objects too."""
    properties = cast(dict[str, Json], schema["properties"])
    filled: Json = {
        name: None
        for name, prop in properties.items()
        if {"type": "null"} in cast(list[Json], prop.get("anyOf", []))
    }
    for name, value in example.items():
        ref = properties.get(name, {}).get("$ref")
        if isinstance(ref, str) and isinstance(value, dict):
            nested = schemas[ref.rsplit("/", 1)[-1]]
            value = _with_nulls(schemas, nested, cast(Json, value))
        filled[name] = value
    return filled


def _request_schema(path: str, method: str) -> Json:
    paths = cast(dict[str, dict[str, Json]], app.openapi()["paths"])
    body = cast(Json, paths[path][method]["requestBody"])
    return cast(Json, cast(Json, body["content"])["application/json"])


def test_reorder_body_example_is_valid() -> None:
    schema = cast(Json, _request_schema("/habits/order", "put")["schema"])
    examples = cast(list[object], schema["examples"])

    assert examples == [[3, 1, 2]]
    _ = TypeAdapter(list[int]).validate_python(examples[0])


def test_patch_named_examples_are_valid() -> None:
    examples = cast(
        dict[str, Json], _request_schema("/habits/{habit_id}", "patch")["examples"]
    )

    assert set(examples) == {"rename", "archive", "unarchive", "color"}
    for example in examples.values():
        _ = HabitUpdate.model_validate(example["value"])


def test_list_habits_status_query_parameter() -> None:
    spec = app.openapi()
    paths = cast(dict[str, dict[str, Json]], spec["paths"])
    parameters = cast(list[Json], paths["/habits"]["get"]["parameters"])
    (parameter,) = parameters
    schemas = cast(dict[str, Json], cast(Json, spec["components"])["schemas"])

    assert (parameter["name"], parameter["in"]) == ("status", "query")
    assert parameter["required"] is False
    assert cast(Json, parameter["schema"])["default"] == "active"
    assert schemas["HabitStatus"]["enum"] == ["active", "archived", "all"]


def _operation(path: str, method: str) -> Json:
    paths = cast(dict[str, dict[str, Json]], app.openapi()["paths"])
    return paths[path][method]


def _response_schema(operation: Json, code: str) -> Json:
    response = cast(dict[str, Json], operation["responses"])[code]
    content = cast(dict[str, Json], response["content"])
    return cast(Json, content["application/json"]["schema"])


def test_overview_documents_the_envelope_etag_and_304() -> None:
    operation = _operation("/overview", "get")
    schemas = cast(dict[str, Json], cast(Json, app.openapi()["components"])["schemas"])
    habits = cast(dict[str, Json], schemas["Overview"]["properties"])["habits"]

    assert _response_schema(operation, "200") == {
        "$ref": "#/components/schemas/Overview"
    }
    assert habits["items"] == {"$ref": "#/components/schemas/HabitOverview"}
    responses = cast(dict[str, Json], operation["responses"])
    assert {"304", "422"} <= set(responses)
    for code in ("200", "304"):
        assert "ETag" in cast(Json, responses[code]["headers"]), code
    parameters = cast(list[Json], operation["parameters"])
    assert {p["name"] for p in parameters if p["in"] == "query"} == {"today", "days"}


def test_check_in_put_documents_the_stored_check_in() -> None:
    path = "/habits/{habit_id}/check-ins/{day}"
    operation = _operation(path, "put")
    parameters = cast(list[Json], operation["parameters"])
    body = cast(Json, _request_schema(path, "put")["schema"])

    assert _response_schema(operation, "200") == {
        "$ref": "#/components/schemas/CheckInRead"
    }
    assert {p["in"] for p in parameters} == {"path"}
    assert body == {"$ref": "#/components/schemas/CheckInUpdate"}
    schemas = cast(dict[str, Json], cast(Json, app.openapi()["components"])["schemas"])
    assert schemas["CheckInUpdate"]["examples"] == [{"level": 1}]


def test_detail_documents_the_body_etag_304_and_parameters() -> None:
    operation = _operation("/habits/{habit_id}/detail", "get")

    assert _response_schema(operation, "200") == {
        "$ref": "#/components/schemas/HabitDetail"
    }
    responses = cast(dict[str, Json], operation["responses"])
    assert {"304", "404", "422"} <= set(responses)
    for code in ("200", "304"):
        assert "ETag" in cast(Json, responses[code]["headers"]), code
    parameters = cast(list[Json], operation["parameters"])
    query = {p["name"] for p in parameters if p["in"] == "query"}
    assert query == {"today", "from", "to"}


def test_views_document_the_same_200_and_304() -> None:
    overview = cast(dict[str, Json], _operation("/overview", "get")["responses"])
    path = "/habits/{habit_id}/detail"
    detail = cast(dict[str, Json], _operation(path, "get")["responses"])

    assert overview["304"] == detail["304"]
    assert overview["200"]["headers"] == detail["200"]["headers"]


def test_overview_documents_the_days_range() -> None:
    parameters = cast(list[Json], _operation("/overview", "get")["parameters"])
    schema = next(cast(Json, p["schema"]) for p in parameters if p["name"] == "days")

    assert (schema["minimum"], schema["maximum"]) == (1, 366)


def test_protected_operations_document_bearer_and_401() -> None:
    spec = app.openapi()
    schemes = cast(Json, cast(Json, spec["components"])["securitySchemes"])
    paths = cast(dict[str, dict[str, Json]], spec["paths"])

    assert cast(Json, schemes["HTTPBearer"])["scheme"] == "bearer"
    for path, operations in paths.items():
        for method, operation in operations.items():
            assert operation["security"] == [{"HTTPBearer": []}], (method, path)
            response = cast(dict[str, Json], operation["responses"])["401"]
            content = cast(dict[str, Json], response["content"])
            schema = content["application/problem+json"]["schema"]
            assert schema == {"$ref": "#/components/schemas/Problem"}, (method, path)
