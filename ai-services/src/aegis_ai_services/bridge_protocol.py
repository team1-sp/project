"""Loads the AgentBridge protocol from the repository's proto/agent_bridge.proto.

The Python modules are generated with grpcio-tools when first needed, so the .proto file stays the
only source of the contract (srs.nfr.4.11) and no generated code is committed.
"""

import importlib
import sys
import tempfile
from pathlib import Path
from types import ModuleType

DEFAULT_PROTO = Path(__file__).resolve().parents[3] / "proto" / "agent_bridge.proto"


def load_agent_bridge(proto_file: Path = DEFAULT_PROTO) -> tuple[ModuleType, ModuleType]:
    """Returns the (messages, services) modules generated from the AgentBridge proto file."""
    from grpc_tools import protoc

    if not proto_file.is_file():
        raise FileNotFoundError(f"AgentBridge proto file not found: {proto_file}")
    out_dir = Path(tempfile.mkdtemp(prefix="aegis-bridge-proto-"))
    include = Path(protoc.__file__).parent / "_proto"
    result = protoc.main(
        [
            "grpc_tools.protoc",
            f"--proto_path={proto_file.parent}",
            f"--proto_path={include}",
            f"--python_out={out_dir}",
            f"--grpc_python_out={out_dir}",
            str(proto_file),
        ]
    )
    if result != 0:
        raise RuntimeError(f"protoc failed for {proto_file} with exit code {result}")
    sys.path.insert(0, str(out_dir))
    stem = proto_file.stem
    return importlib.import_module(f"{stem}_pb2"), importlib.import_module(f"{stem}_pb2_grpc")
