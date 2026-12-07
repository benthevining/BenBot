# lichess-bot configuration

The BenBot executable integrates with lichess using the [lichess-bot script](https://github.com/lichess-bot-devs/lichess-bot). They provide a Docker base image; the Dockerfile in this directory builds our engine and copies the configuration file into place inside this image. This Docker image is then run on a VPS. See the `tag_and_release.yml` workflow file.

The lichess API token isn't stored in the image (which is public on Dockerhub). It's passed to the container when it's started, in the `LICHESS_BOT_TOKEN` environment variable, which lichess-bot reads in place of the `token` in `config.yml`:

```sh
docker run -d --name benbot --restart unless-stopped -e LICHESS_BOT_TOKEN=<token> benvining/benbot-lichess:<tag>
```

The release workflow does this on the VPS, with the token from the `LICHESS_TOKEN` repository secret.
