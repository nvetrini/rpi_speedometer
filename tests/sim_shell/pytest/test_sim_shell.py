# SPDX-License-Identifier: Apache-2.0
"""
Pytest harness tests for the sim shell commands on native_sim.

Each test sends a `sim` shell command via the twister_harness Shell helper
and asserts the expected response appears in the serial output.
"""

import logging

import pytest
from twister_harness import Shell

logger = logging.getLogger(__name__)


def test_reed_toggle(shell: Shell):
    """sim reed toggles the reed switch and reports the new state."""
    lines = shell.exec_command("sim reed")
    pytest.LineMatcher(lines).fnmatch_lines(["reed switch -> [01]"])


def test_wheel_revolutions(shell: Shell):
    """sim wheel N M simulates N revolutions and reports completion."""
    lines = shell.exec_command("sim wheel 3 100")
    pytest.LineMatcher(lines).fnmatch_lines(["simulated 3 wheel revolutions"])


def test_button2_press(shell: Shell):
    """sim button2 acknowledges the button press."""
    lines = shell.exec_command("sim button2")
    pytest.LineMatcher(lines).fnmatch_lines(["button 2 pressed"])


def test_battery_set(shell: Shell):
    """sim battery MV sets the emulated ADC voltage."""
    lines = shell.exec_command("sim battery 2800")
    pytest.LineMatcher(lines).fnmatch_lines(["battery set to 2800 mV"])


def test_double_press_button1_enters_settings(shell: Shell):
    """Two quick sim button1 presses enter settings mode (INF log).

    Wait for the app to finish initializing, then send both presses
    back-to-back so they arrive within MODE_SWITCH_DELAY_MS (500 ms).
    """
    shell.wait_for_prompt(timeout=10.0)
    # Wait for app readiness before sending button commands
    shell._device.readlines_until(regex="Ready to spin", timeout=10.0, print_output=False)
    shell._device.clear_buffer()
    shell._device.write(b"sim button1\nsim button1\n\n")
    lines = shell._device.readlines_until(
        regex="Entering settings mode", timeout=5.0, print_output=True
    )
    pytest.LineMatcher(lines).fnmatch_lines(["*Entering settings mode*"])


def test_sim_help_lists_subcommands(shell: Shell):
    """sim --help lists all available subcommands."""
    lines = shell.exec_command("sim --help")
    matcher = pytest.LineMatcher(lines)
    matcher.fnmatch_lines(["*reed*"])
    matcher.fnmatch_lines(["*wheel*"])
    matcher.fnmatch_lines(["*button1*"])
    matcher.fnmatch_lines(["*button2*"])
    matcher.fnmatch_lines(["*battery*"])
