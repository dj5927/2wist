# Release signing

The updater inside 2wist installs a release only if it has an Ed25519 signature of a key that the installed version already knows. The SHA-256 on GitHub does not replace this: whoever takes over the GitHub account could change both the ZIP and its SHA-256, but cannot make a signature.

Every release therefore has one more file, `2wist-vX.Y.Z-BananaOS-RG-DS.zip.sig`:

```text
2wist-release-v1
tag vX.Y.Z
asset 2wist-vX.Y.Z-BananaOS-RG-DS.zip
size <bytes>
sha256 <64 hex digits>
sig <key id> <base64 signature>
```

The first five lines are signed. The key id is the first 16 hex digits of the SHA-256 of the public key. The updater makes the five lines itself, compares them and checks the signature before it downloads the ZIP. Then the ZIP has to match the signed size and SHA-256, and every file in it the list `FILES.txt`. If OpenSSL cannot be loaded, nothing is installed.

## Keys

`KEYS` in `launcher/menu/update.py` holds two public keys: the one in use and a spare. `tools/package.py` refuses to pack without two different ones.

**The private keys belong to the owner alone. They never go into the repository, GitHub, CI or a chat.** They are protected with a passphrase, and `tools/sign-update.py` refuses a key without one or a key inside the repository. The tests make throwaway keys of their own.

## Sign a release

On Linux or WSL with OpenSSL 3, from the root of the repository. OpenSSL asks for the passphrase; the script does not see it.

```sh
python3 tools/sign-update.py --key /path/to/key.pem --previous OLD.zip 2wist-vX.Y.Z-BananaOS-RG-DS.zip
```

Give every earlier version with the updater whose users must be able to install this one as `--previous`. Only the first release with the updater has none; 0.1.0 has no updater. Upload the ZIP and the `.sig` to a draft release, download both again and check them before publishing:

```sh
python3 tools/sign-update.py --check --previous OLD.zip 2wist-vX.Y.Z-BananaOS-RG-DS.zip
```

A release without its `.sig` is offered in the list, but the installation is refused.

## Change a key

Put the new public key into `KEYS` and sign that release with a key that the installed versions already know. If both private keys are lost, players have to install the next version from the ZIP by hand once.

## What an update does

The new version is unpacked beside the old one and checked. Then `app`, `menu` and the texts change places. If this breaks off, or the new game list does not show a picture, the app tile brings the old version back at the next start. Saves, memory cards, covers and settings are not touched. The tile itself (`store/tiles`) is never replaced by an update.

`launcher/menu/test_update.py` tests all of this against a stand-in for GitHub, also with the power going off at every step.
