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
    assert "".join(pieces) == ScriptedAnswers.load(DEFAULT_ANSWERS).answer("script move")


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


PLAYER_STATIC = (
    'entity id=7 name="Player" scene="0x1" runtime=false\n'
    "  component Position x=0 y=1 rotation=0 scaleX=1 scaleY=1\n"
    "  component RigidBody bodyType=Static mass=1 gravityScale=1 linearDamping=0\n"
    "  component BoxCollider width=1 height=1\n"
)


def test_answer_streams_an_answer_about_the_selected_entity(bridge) -> None:
    messages, stub = bridge
    request = messages.AssistantRequest(
        request_id="r3",
        question="Why doesn't my player move?",
        semantic_graph_structure=PLAYER_STATIC,
    )
    text = "".join(chunk.text for chunk in stub.Answer(request, timeout=30))
    assert text.startswith('"Player" has a RigidBody whose Body Type is Static.')


def test_selection_answers_follow_the_selected_components() -> None:
    answers = ScriptedAnswers.load(DEFAULT_ANSWERS)
    question = "Why doesn't my player move?"
    dynamic = PLAYER_STATIC.replace("Static", "Dynamic")
    no_body = "\n".join(line for line in PLAYER_STATIC.splitlines() if "RigidBody" not in line)
    assert "Static" in answers.answer(question, PLAYER_STATIC)
    assert "has no RigidBody" in answers.answer(question, no_body)
    # A Dynamic body with a collider has nothing wrong, so the general answer is given.
    assert answers.answer(question, dynamic) == answers.answer(question)
    weightless = PLAYER_STATIC.replace("gravityScale=1 ", "gravityScale=0 ")
    assert "Gravity Scale 0" in answers.answer("Why doesn't it fall?", weightless)
    no_collider = "\n".join(line for line in dynamic.splitlines() if "BoxCollider" not in line)
    assert "no collider" in answers.answer("Why does it fall through the floor?", no_collider)
    assert "Gravity Scale 1" in answers.answer("Why is my player falling?", dynamic)


PLATFORM = (
    'entity id=9 name="MovingPlatform" scene="0x1" runtime=false\n'
    "  component Position x=13 y=0 rotation=0 scaleX=1 scaleY=1\n"
    "  component RigidBody bodyType=Kinematic mass=1 gravityScale=1 linearDamping=0\n"
    "  component BoxCollider width=4 height=0.5\n"
    "  component MovingPlatform travelX=6 travelY=0 speed=2.5 waitTime=0.5\n"
)


def test_platform_answers_name_the_missing_script_the_disabled_script_or_static() -> None:
    answers = ScriptedAnswers.load(DEFAULT_ANSWERS)
    question = "Why doesn't the moving platform move?"
    no_script = "\n".join(line for line in PLATFORM.splitlines() if "component Moving" not in line)
    disabled = PLATFORM.replace("waitTime=0.5", "waitTime=0.5 (disabled)")
    static = PLATFORM.replace("Kinematic", "Static")
    assert '"MovingPlatform" has no MovingPlatform component' in answers.answer(question, no_script)
    assert "component is disabled" in answers.answer(question, disabled)
    assert "Body Type is Static" in answers.answer(question, static)
    # Another component's "(disabled)" is not the script's.
    other = PLATFORM.replace("height=0.5", "height=0.5 (disabled)")
    assert "disabled" not in answers.answer(question, other)


def test_without_a_selection_no_selection_answer_matches() -> None:
    answers = ScriptedAnswers.load(DEFAULT_ANSWERS)
    assert "Static" not in answers.answer("Why doesn't my player move?", "")


def test_context_and_without_and_name_placeholder(tmp_path: Path) -> None:
    file = tmp_path / "answers.json"
    file.write_text(
        '{"fallback": "none", "answers": ['
        '{"keywords": ["q"], "context": ["Red"], "without": ["Blue"], "answer": "{name} red"},'
        '{"keywords": ["q"], "answer": "plain"}]}',
        encoding="utf-8",
    )
    answers = ScriptedAnswers.load(file)
    assert answers.answer("Q", 'entity id=1 name="Box" scene="" runtime=false\nred') == '"Box" red'
    assert answers.answer("q", "red") == "the selected entity red"
    assert answers.answer("q", "red blue") == "plain"
    assert answers.answer("q") == "plain"
