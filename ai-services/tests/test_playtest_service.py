from collections.abc import Iterator
from contextlib import contextmanager

import grpc
import pytest
from grpc_health.v1 import health_pb2, health_pb2_grpc

from aegis_ai_services.bridge_protocol import load_agent_bridge
from aegis_ai_services.playtest_service import SERVICE_NAME, Agent, build_agent_server


@contextmanager
def serving(agent: Agent) -> Iterator[grpc.Channel]:
    server, port = build_agent_server(agent)
    server.start()
    try:
        with grpc.insecure_channel(f"127.0.0.1:{port}") as channel:
            yield channel
    finally:
        server.stop(grace=None)


def test_agent_sees_the_observation_and_its_input_comes_back_in_order() -> None:
    messages, services = load_agent_bridge()
    seen = []

    def agent(observation):
        seen.append(observation)
        return [("Interact", True), ("Interact", False)]

    observation = messages.Observation(game_instance_id=4, sequence=17, input_actions=["Interact"])
    player = observation.entities.add(id=2**32 + 5, enabled=True)
    player.position.x = 1.5
    player.inventory.item_ids.append(2**64 - 1)
    observation.map_bounds.add().max.x = 8.0
    with serving(agent) as channel:
        action = services.AgentBridgeStub(channel).Exchange(observation, timeout=5)

    assert seen == [observation]
    assert list(seen[0].entities[0].inventory.item_ids) == [2**64 - 1]
    assert seen[0].map_bounds[0].max.x == 8.0
    assert (action.game_instance_id, action.sequence) == (4, 17)
    assert [(t.action, t.down) for t in action.transitions] == [
        ("Interact", True),
        ("Interact", False),
    ]


def test_error_in_the_agent_fails_the_exchange() -> None:
    messages, services = load_agent_bridge()

    def agent(observation):
        raise ValueError("lost")

    with serving(agent) as channel, pytest.raises(grpc.RpcError) as error:
        services.AgentBridgeStub(channel).Exchange(messages.Observation(), timeout=5)
    assert error.value.code() == grpc.StatusCode.UNKNOWN


def test_health_check_answers_serving() -> None:
    with serving(lambda observation: []) as channel:
        response = health_pb2_grpc.HealthStub(channel).Check(
            health_pb2.HealthCheckRequest(service=SERVICE_NAME), timeout=5
        )
    assert response.status == health_pb2.HealthCheckResponse.SERVING
