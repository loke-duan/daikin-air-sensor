"""Create ignored local credentials without overwriting an existing file."""
import base64
import os
from pathlib import Path
import secrets

ROOT = Path(__file__).resolve().parents[1]

def main():
    path = ROOT / 'devices/secrets.yaml'
    contents = (
        '# Local only. Keep API/OTA credentials private and preserve them for updates.\n'
        f'api_encryption_key: {base64.b64encode(secrets.token_bytes(32)).decode()}\n'
        f'ota_password: {secrets.token_urlsafe(24)}\n'
    )
    try:
        descriptor = os.open(path, os.O_WRONLY | os.O_CREAT | os.O_EXCL, 0o600)
    except FileExistsError:
        print('devices/secrets.yaml already exists; kept unchanged.')
        return
    with os.fdopen(descriptor, 'w') as stream:
        stream.write(contents)
    print('Created ignored devices/secrets.yaml with API/OTA credentials. Set up Wi-Fi through the device hotspot.')

if __name__ == '__main__':
    main()
