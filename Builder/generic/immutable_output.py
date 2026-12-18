"""Publish a verified file without overwriting a different signed artifact."""
import hashlib
import os


def publish_verified(staged, destination):
    """Require unique, verified staging on the same volume as destination."""
    original = staged.read_bytes()
    try:
        if os.name == "nt":
            # Windows rename fails if the destination exists.
            os.rename(staged,destination)
        else:
            os.link(staged,destination)
    except FileExistsError:
        if destination.read_bytes() != original:
            raise FileExistsError(f"Different signed artifact already exists at {destination}")
    return hashlib.sha256(original).hexdigest()
