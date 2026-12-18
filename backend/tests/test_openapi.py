from typing import cast

from fastapi.testclient import TestClient
from pydantic import BaseModel, TypeAdapter

from habit_tracker_api.main import app
from habit_tracker_api.schemas import HabitCreate, HabitRead, HabitUpdate

type Json = dict[str, object]


def test_docs_page_is_scalar(client: TestClient) -> None:
    response = client.get("/docs")

    assert response.status_code == 200
    assert "scalar" in response.text.lower()


def test_schema_examples_are_valid() -> None:
    """Each example in the served spec, with the null fields it leaves out put back."""
    schemas = cast(dict[str, Json], cast(Json, app.openapi()["components"])["schemas"])
    models: list[type[BaseModel]] = [HabitCreate, HabitUpdate, HabitRead]
    for model in models:
        schema = schemas[model.__name__]
        properties = cast(dict[str, Json], schema["properties"])
        nullable = {
            name: None
            for name, prop in properties.items()
            if {"type": "null"} in cast(list[Json], prop.get("anyOf", []))
        }
        examples = cast(list[Json], schema["examples"])
        assert examples, model.__name__
        for example in examples:
            _ = model.model_validate(nullable | example)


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
