"""A demo AI service with scripted answers, for showing the Editor's AI Assistant (#472).

It speaks the Editor's AgentBridge contract on localhost: the gRPC health check, ListModels and
Answer. Answers come from a JSON file of keyword-matched questions; it calls no language model.
An answer can also require text in the request's context document (`context`) or its absence
(`without`), or one line of it to hold all of `line`, so that it answers about what is selected in the Editor, and it can name the first
selected entity with `{name}`.

    python -m aegis_ai_services.demo_service --port 50051
"""

import argparse
import json
import re
import time
from collections.abc import Iterator
from concurrent import futures
from dataclasses import dataclass
from pathlib import Path

import grpc
from grpc_health.v1 import health, health_pb2, health_pb2_grpc

from aegis_ai_services.bridge_protocol import DEFAULT_PROTO, load_agent_bridge

SERVICE_NAME = "aegis.bridge.v1.AgentBridge"
MODEL_ID = "aegis-demo-scripted"
MODEL_NAME = "Demo (scripted answers)"
DEFAULT_ANSWERS = Path(__file__).with_name("demo_answers.json")


@dataclass(frozen=True)
class ScriptedAnswer:
    keywords: tuple[str, ...]
    answer: str
    context: tuple[str, ...] = ()
    without: tuple[str, ...] = ()
    line: tuple[str, ...] = ()

    def matches(self, question: str, context: str) -> bool:
        return (
            all(word in question for word in self.keywords)
            and all(text in context for text in self.context)
            and not any(text in context for text in self.without)
            and (
                not self.line
                or any(all(text in row for text in self.line) for row in context.splitlines())
            )
        )


def _lowered(entry: dict, key: str) -> tuple[str, ...]:
    return tuple(text.lower() for text in entry.get(key, ()))


def selected_name(context: str) -> str:
    """The name of the first entity in the context document, or "the selected entity"."""
    match = re.search(r'^entity id=\S+ name="([^"]*)"', context, re.MULTILINE)
    return f'"{match.group(1)}"' if match and match.group(1) else "the selected entity"


@dataclass(frozen=True)
class ScriptedAnswers:
    fallback: str
    answers: tuple[ScriptedAnswer, ...]

    @classmethod
    def load(cls, path: Path) -> "ScriptedAnswers":
        data = json.loads(path.read_text(encoding="utf-8"))
        answers = tuple(
            ScriptedAnswer(
                _lowered(entry, "keywords"),
                entry["answer"],
                _lowered(entry, "context"),
                _lowered(entry, "without"),
                _lowered(entry, "line"),
            )
            for entry in data["answers"]
        )
        return cls(data["fallback"], answers)

    def answer(self, question: str, context: str = "") -> str:
        """The first answer whose keywords and context all match, else the fallback.

        `context` is the request's context document (`semantic_graph_structure`); an answer that
        needs context text matches only when the Editor attached it, for example the Selection.
        """
        text = question.lower()
        lowered_context = context.lower()
        for entry in self.answers:
            if entry.matches(text, lowered_context):
                return entry.answer.replace("{name}", selected_name(context))
        return self.fallback


def chunks(text: str, words_per_chunk: int = 4) -> Iterator[str]:
    words = text.split(" ")
    for start in range(0, len(words), words_per_chunk):
        piece = " ".join(words[start : start + words_per_chunk])
        yield piece if start + words_per_chunk >= len(words) else piece + " "


def build_server(
    port: int,
    answers: ScriptedAnswers,
    proto_file: Path = DEFAULT_PROTO,
    chunk_delay: float = 0.05,
) -> tuple[grpc.Server, int]:
    """Builds the service on 127.0.0.1; returns the unstarted server and its bound port."""
    messages, services = load_agent_bridge(proto_file)

    class DemoAgentBridge(services.AgentBridgeServicer):
        def ListModels(self, request, context):  # noqa: N802 (gRPC method name)
            model = messages.Model(identifier=MODEL_ID, display_name=MODEL_NAME)
            return messages.ListModelsResponse(models=[model])

        def Answer(self, request, context):  # noqa: N802 (gRPC method name)
            for piece in chunks(answers.answer(request.question, request.semantic_graph_structure)):
                if not context.is_active():
                    return
                yield messages.AssistantChunk(text=piece)
                time.sleep(chunk_delay)

        def Exchange(self, request, context):  # noqa: N802 (gRPC method name)
            context.abort(grpc.StatusCode.UNIMPLEMENTED, "The demo service has no playtest agent.")

    server = grpc.server(futures.ThreadPoolExecutor(max_workers=4))
    services.add_AgentBridgeServicer_to_server(DemoAgentBridge(), server)
    health_servicer = health.HealthServicer()
    health_servicer.set("", health_pb2.HealthCheckResponse.SERVING)
    health_servicer.set(SERVICE_NAME, health_pb2.HealthCheckResponse.SERVING)
    health_pb2_grpc.add_HealthServicer_to_server(health_servicer, server)
    bound = server.add_insecure_port(f"127.0.0.1:{port}")
    if bound == 0:
        raise OSError(f"Cannot listen on 127.0.0.1:{port}")
    return server, bound


def main(argv: list[str] | None = None) -> None:
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--port", type=int, default=50051)
    parser.add_argument("--answers", type=Path, default=DEFAULT_ANSWERS)
    parser.add_argument("--proto", type=Path, default=DEFAULT_PROTO)
    args = parser.parse_args(argv)

    server, port = build_server(args.port, ScriptedAnswers.load(args.answers), args.proto)
    server.start()
    print(f"Aegis demo AI service (scripted answers) on 127.0.0.1:{port}. Ctrl+C stops it.")
    try:
        server.wait_for_termination()
    except KeyboardInterrupt:
        server.stop(grace=1)


if __name__ == "__main__":
    main()
