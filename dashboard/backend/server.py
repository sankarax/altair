
import asyncio
import json

from collections import Counter, deque
from contextlib import asynccontextmanager
from pathlib import Path

from fastapi import FastAPI, WebSocket, WebSocketDisconnect
from fastapi import HTTPException
from fastapi.middleware.cors import CORSMiddleware
from pydantic import BaseModel


ROOT = Path(__file__).resolve().parents[2]
EXECUTABLE = ROOT / "build" / "altair"
FLIGHT_DATA = ROOT / "data" / "processed" / "sr22_flight.csv"


class CommandRequest(BaseModel):
    command: str


class AltairEngine:

    def __init__(self):
        self.process = None
        self.tasks = []
        self.clients = set()

        self.latest = {}
        self.logs = deque(maxlen=500)
        self.counts = Counter()

        self.invalid_messages = 0
        self.dropped_messages = 0

        self.command_lock = asyncio.Lock()

    @property
    def running(self):
        if self.process is None:
            return False

        return self.process.returncode is None

    async def start(self):
        if not EXECUTABLE.is_file():
            raise RuntimeError("ALTAIR executable not found")

        if not FLIGHT_DATA.is_file():
            raise RuntimeError("Flight dataset not found")

        self.process = await asyncio.create_subprocess_exec(
            str(EXECUTABLE),
            "--flight",
            str(FLIGHT_DATA),
            "--speed",
            "10",
            "--interactive",
            cwd=str(ROOT),
            stdin=asyncio.subprocess.PIPE,
            stdout=asyncio.subprocess.PIPE,
            stderr=asyncio.subprocess.PIPE,
        )

        telemetry_task = asyncio.create_task(self.read_telemetry())
        log_task = asyncio.create_task(self.read_logs())

        self.tasks = [telemetry_task, log_task]

        print("ALTAIR engine started")

    async def stop(self):
        if self.running:
            self.process.terminate()

            try:
                await asyncio.wait_for(
                    self.process.wait(), timeout=3
                )
            except asyncio.TimeoutError:
                self.process.kill()
                await self.process.wait()

        for task in self.tasks:
            task.cancel()

        await asyncio.gather(
            *self.tasks,
            return_exceptions=True,
        )

        print("ALTAIR engine stopped")

    def broadcast(self, message):
        for queue in tuple(self.clients):
            if queue.full():
                queue.get_nowait()
                self.dropped_messages += 1

            queue.put_nowait(message)

    async def read_telemetry(self):
        while True:
            line = await self.process.stdout.readline()

            if not line:
                break

            try:
                message = json.loads(line)

                if not isinstance(message, dict):
                    raise ValueError("Expected JSON object")

                message_type = message["type"]

                if not isinstance(message_type, str):
                    raise ValueError("Invalid message type")

                key = message_type

                if message_type == "health":
                    key = f"health_{message['component_id']}"

                self.latest[key] = message
                self.counts[message_type] += 1

                self.broadcast(message)

            except (ValueError, KeyError, TypeError):
                self.invalid_messages += 1

    async def read_logs(self):
        while True:
            line = await self.process.stderr.readline()

            if not line:
                break

            text = line.decode(
                "utf-8", errors="replace"
            ).strip()

            if text:
                self.logs.append(text)

                self.broadcast({
                    "type": "log",
                    "message": text,
                })

    async def send_command(self, command):
        command = command.strip()

        if not command:
            raise ValueError("Invalid command")

        if len(command) > 128:
            raise ValueError("Invalid command")

        if "\n" in command or "\r" in command or "\x00" in command:
            raise ValueError("Invalid command")

        async with self.command_lock:
            if not self.running:
                raise RuntimeError("ALTAIR is not running")

            self.process.stdin.write(
                (command + "\n").encode("utf-8")
            )

            await self.process.stdin.drain()

    def status(self):
        return {
            "running": self.running,
            "clients": len(self.clients),
            "message_counts": dict(self.counts),
            "total_messages": sum(self.counts.values()),
            "invalid_messages": self.invalid_messages,
            "dropped_messages": self.dropped_messages,
        }


engine = AltairEngine()


@asynccontextmanager
async def lifespan(app: FastAPI):
    await engine.start()

    try:
        yield
    finally:
        await engine.stop()


app = FastAPI(
    title="ALTAIR Avionics API",
    version="0.1.0",
    lifespan=lifespan,
)


app.add_middleware(
    CORSMiddleware,
    allow_origins=[
        "http://localhost:5173",
        "http://127.0.0.1:5173",
        "http://localhost:5174",
        "http://127.0.0.1:5174",
    ],
    allow_methods=["GET", "POST"],
    allow_headers=["*"],
)


@app.get("/api/status")
async def get_status():
    return engine.status()


@app.get("/api/snapshot")
async def get_snapshot():
    return engine.latest


@app.get("/api/logs")
async def get_logs():
    return list(engine.logs)


@app.post("/api/command")
async def post_command(request: CommandRequest):
    try:
        await engine.send_command(request.command)

    except ValueError as error:
        raise HTTPException(
            status_code=400,
            detail=str(error),
        )

    except (RuntimeError, OSError) as error:
        raise HTTPException(
            status_code=503,
            detail=str(error),
        )

    return {
        "forwarded": True,
        "command": request.command,
    }


@app.websocket("/ws")
async def websocket_endpoint(websocket: WebSocket):
    await websocket.accept()

    queue = asyncio.Queue(maxsize=256)
    engine.clients.add(queue)

    async def send_messages():
        await websocket.send_json({
            "type": "snapshot",
            "data": dict(engine.latest),
        })

        while True:
            message = await queue.get()
            await websocket.send_json(message)

    async def receive_messages():
        while True:
            await websocket.receive_text()

    tasks = [
        asyncio.create_task(send_messages()),
        asyncio.create_task(receive_messages()),
    ]

    try:
        await asyncio.wait(
            tasks,
            return_when=asyncio.FIRST_COMPLETED,
        )

    except WebSocketDisconnect:
        pass

    finally:
        engine.clients.discard(queue)

        for task in tasks:
            task.cancel()

        await asyncio.gather(
            *tasks,
            return_exceptions=True,
        )
