#!/usr/bin/env python3
"""Launch the calculator deployment workspace (normally via ./deploy.sh)."""

from deploy_tool.app import DeployApp


if __name__ == "__main__":
    DeployApp().run()
