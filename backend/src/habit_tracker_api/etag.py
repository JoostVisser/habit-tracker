"""ETags for the views: the SHA-256 of the exact body, a 304 while it still matches, and
the docs of both."""

import hashlib

from fastapi import Response

ETAG_HEADER = {
    "ETag": {
        "description": "A hash of the body; send it back in If-None-Match.",
        "schema": {"type": "string"},
    }
}

# The 200 and 304 of a view's `responses`.
VIEW_RESPONSES: dict[int | str, dict[str, object]] = {
    200: {"headers": ETAG_HEADER},
    304: {
        "description": "Not modified: the ETag in If-None-Match still matches.",
        "headers": ETAG_HEADER,
    },
}


def etag_response(body: bytes, if_none_match: str | None) -> Response:
    """The JSON body with its ETag, or a 304 without a body when If-None-Match matches."""
    # A hash of the exact bytes sent: the body holds no timestamps, so the same data
    # always gives the same ETag.
    etag = f'"{hashlib.sha256(body).hexdigest()}"'
    if if_none_match is not None and _matches(etag, if_none_match):
        return Response(status_code=304, headers={"ETag": etag})
    return Response(body, media_type="application/json", headers={"ETag": etag})


def _matches(etag: str, if_none_match: str) -> bool:
    """Whether an If-None-Match header matches: `*`, or one of its ETags, a weak one (W/)
    compared as strong (RFC 9110). A view only answers when its resource exists, so `*`
    always matches."""
    tags = {tag.strip().removeprefix("W/") for tag in if_none_match.split(",")}
    return "*" in tags or etag in tags
