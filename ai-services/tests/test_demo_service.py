from pathlib import Path

import grpc
import pytest
from grpc_health.v1 import health_pb2, health_pb2_grpc

from aegis_ai_services.bridge_protocol import load_agent_bridge
from aegis_ai_services.demo_service import (
    DEFAULT_ANSWERS,
    MODEL_ID,
    MODEL_NAME,
    SERVICE_NAME,
    ScriptedAnswers,
    build_server,
    chunks,
)


@pytest.fixture(scope="module")
def channel():
    server, port = build_server(0, ScriptedAnswers.load(DEFAULT_ANSWERS), chunk_delay=0)
    server.start()
    with grpc.insecure_channel(f"127.0.0.1:{port}") as open_channel:
        yield open_channel
    server.stop(grace=None)


@pytest.fixture(scope="module")
def bridge(channel):
    messages, services = load_agent_bridge()
    return messages, services.AgentBridgeStub(channel)


def test_health_check_answers_serving_for_the_agent_bridge(channel) -> None:
    stub = health_pb2_grpc.HealthStub(channel)
    response = stub.Check(health_pb2.HealthCheckRequest(service=SERVICE_NAME), timeout=5)
    assert response.status == health_pb2.HealthCheckResponse.SERVING


def test_list_models_names_the_scripted_demo_model(bridge) -> None:
    messages, stub = bridge
    response = stub.ListModels(messages.ListModelsRequest(), timeout=5)
    assert [(m.identifier, m.display_name) for m in response.models] == [(MODEL_ID, MODEL_NAME)]


def test_answer_streams_the_matching_scripted_answer(bridge) -> None:
    messages, stub = bridge
    request = messages.AssistantRequest(
        request_id="r1", model_id=MODEL_ID, question="How do I MOVE the player with a script?"
    )
    pieces = [chunk.text for chunk in stub.Answer(request, timeout=30)]
    assert len(pieces) > 1
    assert "".join(pieces) == ScriptedAnswers.load(DEFAULT_ANSWERS).answers[0][1]


def test_answer_gives_the_fallback_for_an_unknown_question(bridge) -> None:
    messages, stub = bridge
    request = messages.AssistantRequest(request_id="r2", question="What is the weather?")
    text = "".join(chunk.text for chunk in stub.Answer(request, timeout=30))
    assert text == ScriptedAnswers.load(DEFAULT_ANSWERS).fallback


def test_exchange_is_unimplemented(bridge) -> None:
    messages, stub = bridge
    with pytest.raises(grpc.RpcError) as error:
        stub.Exchange(messages.Observation(), timeout=5)
    assert error.value.code() == grpc.StatusCode.UNIMPLEMENTED


def test_first_answer_whose_keywords_all_match_wins(tmp_path: Path) -> None:
    file = tmp_path / "answers.json"
    file.write_text(
        '{"fallback": "none", "answers": ['
        '{"keywords": ["a", "b"], "answer": "both"}, {"keywords": ["a"], "answer": "one"}]}',
        encoding="utf-8",
    )
    answers = ScriptedAnswers.load(file)
    assert answers.answer("A and B") == "both"
    assert answers.answer("only a") == "one"
    assert answers.answer("nothing") == "none"


def test_chunks_join_back_to_the_text() -> None:
    text = "one two three four five six seven"
    assert "".join(chunks(text, words_per_chunk=3)) == text


def test_missing_proto_file_is_reported(tmp_path: Path) -> None:
    with pytest.raises(FileNotFoundError):
        load_agent_bridge(tmp_path / "missing.proto")
