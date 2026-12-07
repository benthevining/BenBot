# lichess-bot configuration

The BenBot executable integrates with lichess using the [lichess-bot script](https://github.com/lichess-bot-devs/lichess-bot). They provide a Docker base image; the Dockerfile in this directory builds our engine and copies the configuration file into place inside this image. This Docker image is then run on a VPS. See the `tag_and_release.yml` workflow file.

The lichess API token isn't stored in the image (which is public on Dockerhub). It's passed to the container when it's started, in the `LICHESS_BOT_TOKEN` environment variable, which lichess-bot reads in place of the `token` in `config.yml`:

```sh
docker run -d --name benbot --restart unless-stopped -e LICHESS_BOT_TOKEN=<token> -v /opt/syzygy:/syzygy:ro benvining/benbot-lichess:<tag>
```

## Deployment

The `deploy` job in `tag_and_release.yml` runs the new image on the bot's host over SSH, after each release. The host can be any Linux machine that runs Docker & accepts SSH logins; the user needs to be able to run `docker` (root, or a member of the `docker` group). The image is built for x86-64 only.

It uses these settings, from the repository (or the `vps` environment):

| Name | Kind | |
|---|---|---|
| `LICHESS_TOKEN` | secret | The bot account's lichess API token |
| `DEPLOY_HOST` | secret | The host's IP address or hostname |
| `DEPLOY_SSH_KEY` | secret | The private SSH key to log in with |
| `DEPLOY_SSH_PASSPHRASE` | secret | The key's passphrase (empty if it has none) |
| `DEPLOY_HOST_FINGERPRINT` | secret | The SHA256 fingerprint of the host's **ECDSA** SSH key (from `ssh-keygen -lf /etc/ssh/ssh_host_ecdsa_key.pub` on the host). The deploy action's Go SSH client prefers ECDSA over ED25519, so that's the key it checks. Optional, but without it the host isn't verified |
| `DEPLOY_USER` | variable | The user to log in as (default `root`) |
| `DEPLOY_PORT` | variable | The SSH port (default 22) |
| `DEPLOY_URL` | variable | A link shown on the deployment, such as the host's dashboard. Optional |
| `DEPLOY_SYZYGY_DIR` | variable | The directory on the host with the Syzygy tablebases (default `/opt/syzygy`) |

## Syzygy tablebases

The bot uses the 3-4-5 piece Syzygy tablebases (about 1 GB), both in the engine's search (`SyzygyPath`) & through lichess-bot, which plays the tablebase move itself with 5 or fewer pieces. They aren't in the image; the deploy job mounts the host's tablebase directory into the container at `/syzygy`, read-only. To put them on a new host, copy `scripts/DownloadSyzygy.py` there & run:

```sh
mkdir -p /opt/syzygy
python3 DownloadSyzygy.py 5 /opt/syzygy
```
