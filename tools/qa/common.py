import re


class Invalid(ValueError):
    """Only fixed messages may be included in the public report."""


def require(condition, reason):
    if not condition:
        raise Invalid(reason)


def number(text, limit=(1 << 64) - 1):
    require(re.fullmatch(r"[0-9]{1,20}", text) and int(text) <= limit, "invalid integer")
    return int(text)
