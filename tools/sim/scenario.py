"""Shared cut scenario for the simulators.

Program walks through the cameras 1..N, preview is always the next one.
"""

from dataclasses import dataclass


@dataclass
class Cutter:
    cameras: int = 4
    program: int = 1

    @property
    def preview(self) -> int:
        return self.program % self.cameras + 1

    def cut(self) -> None:
        self.program = self.preview

    def tally(self, camera: int) -> int:
        """0 off, 1 program, 2 preview."""
        if camera == self.program:
            return 1
        if camera == self.preview:
            return 2
        return 0
