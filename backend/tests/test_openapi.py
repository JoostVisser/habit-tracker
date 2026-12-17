from typing import cast

from fastapi.testclient import TestClient
from pydantic import TypeAdapter

from habit_tracker_api.main import EXAMPLE_MODELS, app
from habit_tracker_api.schemas import HabitUpdate

type Json = dict[str, object]


def test_docs_page_is_scalar(client: TestClient) -> None:
    response = client.get("/docs")

    assert response.status_code == 200
    assert "scalar" in response.text.lower()


def test_schema_examples_are_valid() -> None:
    """Each example as the served OpenAPI document shows it."""
    schemas = cast(dict[str, Json], cast(Json, app.openapi()["components"])["schemas"])
    for name, model in EXAMPLE_MODELS.items():
        examples = cast(list[Json], schemas[name]["examples"])
        assert examples, name
        for example in examples:
            _ = model.model_validate(example)
    read_example = cast(list[Json], schemas["HabitRead"]["examples"])[0]
    assert set(read_example) == {
        "id",
        "name",
        "maxLevel",
        "color",
        "createdAt",
        "archivedAt",
    }
    assert read_example["archivedAt"] is None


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
