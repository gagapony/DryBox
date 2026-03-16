import os
from pathlib import Path

Import("env")

def load_env_file():
    """Load environment variables from .pioenv file"""
    env_file = Path(".pioenv")
    if env_file.exists():
        with open(env_file, 'r') as f:
            for line in f:
                line = line.strip()
                if line and not line.startswith('#'):
                    key, value = line.split('=', 1)
                    # Add to build flags
                    env.Append(CPPDEFINES=[f"{key}=\"{value}\""])

# Load environment variables
load_env_file()
