"""Serves a Playtest Agent to the Engine over the AgentBridge's Exchange call (US-9.18).

An agent is a function: it gets the Observation message of proto/agent_bridge.proto, the state after
the last tick, and returns the next tick's input as (action, down) pairs, in order. An action stays
held until the agent lets it go. It must answer within the contract's 2 seconds (srs.nfr.4.11), and
from the observation and its own state only, so that a run can be repeated.

    def agent(observation):
        return [("MoveRight", True)] if observation.sequence == 0 else []

    server, port = build_agent_server(agent, port=50052)
    server.start()
"""

from collections.abc import Callable, Iterable
from concurrent import futures
from pathlib import Path
from typing import Any

import grpc
from grpc_health.v1 import health, health_pb2, health_pb2_grpc

from aegis_ai_services.bridge_protocol import DEFAULT_PROTO, load_agent_bridge

SERVICE_NAME = "aegis.bridge.v1.AgentBridge"

Agent = Callable[[Any], Iterable[tuple[str, bool]]]


def build_agent_server(
    agent: Agent, port: int = 0, proto_file: Path = DEFAULT_PROTO
) -> tuple[grpc.Server, int]:
    """Builds the service on 127.0.0.1; returns the unstarted server and its bound port.

    An exception in the agent fails the call, which ends the Engine's run with an error.
    """
    messages, services = load_agent_bridge(proto_file)

    class PlaytestAgentBridge(services.AgentBridgeServicer):
        def Exchange(self, request, context):  # noqa: N802 (gRPC method name)
            return messages.Action(
                game_instance_id=request.game_instance_id,
                sequence=request.sequence,
                transitions=[
                    messages.ActionTransition(action=action, down=down)
                    for action, down in agent(request)
                ],
            )

    # One worker: the agent never runs twice at the same time.
    server = grpc.server(futures.ThreadPoolExecutor(max_workers=1))
    services.add_AgentBridgeServicer_to_server(PlaytestAgentBridge(), server)
    health_servicer = health.HealthServicer()
    health_servicer.set(SERVICE_NAME, health_pb2.HealthCheckResponse.SERVING)
    health_pb2_grpc.add_HealthServicer_to_server(health_servicer, server)
    bound = server.add_insecure_port(f"127.0.0.1:{port}")
    if bound == 0:
        raise OSError(f"Cannot listen on 127.0.0.1:{port}")
    return server, bound
