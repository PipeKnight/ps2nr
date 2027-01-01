"""For the setup of a game: a step may take as long as it needs, and ends only when nothing new has come for a long time.

A fixed limit for a whole step makes a slow computer fail every time, and each new try starts from the beginning. From the setups of WRC 3 and
Battle Gear 3 (MIT, PipeKnight)."""
import os
import subprocess


class Patience:
    """Says when a program has shown nothing new for too long. Every new picture, program, file or log line counts, and the time in all never does.
    Looks are counted, not the clock, which goes on while a Windows computer sleeps."""

    def __init__(self, looks):
        self.looks, self.still, self.seen = looks, 0, None

    def over(self, *signs):
        self.still = self.still + 1 if signs == self.seen else 0
        self.seen = signs
        return self.still >= self.looks


def wait(part, look=lambda: None, log=None, quiet=3600):
    """Waits for a started program (subprocess.Popen) and returns its exit code. Once a second look() returns what has been reached, such as the
    number of the last picture: never the seconds that passed, which would count as progress for ever. log is the open file the program writes
    into. After `quiet` seconds without anything new subprocess.TimeoutExpired is raised; ending the program is up to the caller."""
    patience = Patience(quiet)
    while True:
        try:
            return part.wait(1)
        except subprocess.TimeoutExpired:
            if patience.over(look(), os.fstat(log.fileno()).st_size if log else None):
                raise subprocess.TimeoutExpired(part.args, quiet) from None
