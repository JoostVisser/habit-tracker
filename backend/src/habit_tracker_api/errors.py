"""Our errors, and the RFC 9457 problem+json responses every error becomes (ADR 0009)."""

from http import HTTPStatus

from starlette.responses import JSONResponse

PROBLEM_MEDIA_TYPE = "application/problem+json"


class UnauthorizedError(Exception):
    pass


class NotFoundError(Exception):
    pass


class UnprocessableError(Exception):
    pass


def problem(
    status: int,
    detail: str,
    headers: dict[str, str] | None = None,
    **extensions: object,
) -> JSONResponse:
    """A problem+json response: `type`, `title`, `status`, `detail`, plus extension members."""
    body = {
        "type": "about:blank",
        "title": _phrase(status),
        "status": status,
        "detail": detail,
        **extensions,
    }
    return JSONResponse(
        body, status_code=status, headers=headers, media_type=PROBLEM_MEDIA_TYPE
    )


def _phrase(status: int) -> str:
    try:
        return HTTPStatus(status).phrase
    except ValueError:  # a non-standard code
        return "Error"
