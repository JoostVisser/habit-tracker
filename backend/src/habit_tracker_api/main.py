from fastapi import FastAPI, Request
from scalar_fastapi import add_scalar_reference
from starlette.responses import JSONResponse

from habit_tracker_api.errors import NotFoundError
from habit_tracker_api.routers import habits

app = FastAPI(docs_url=None, redoc_url=None)

_ = add_scalar_reference(app)

app.include_router(habits.router)


@app.exception_handler(NotFoundError)
async def not_found(_request: Request, exc: NotFoundError) -> JSONResponse:
    return JSONResponse(status_code=404, content={"detail": str(exc)})
