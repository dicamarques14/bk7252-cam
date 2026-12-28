<script>
    import {onMount} from "svelte";

    const rtspUrl = `rtsp://${location.hostname}/`;

    // A stream that fails (the camera did not start, or every viewer slot is taken) is tried again until
    // it plays.
    let streamSrc = "/stream";
    let streamFailed = false;
    let retryTimer = null;

    let stats = null;
    let fps = null;
    let last = null; // the previous sample of the camera frames, for the rate

    let copyMessage = null;
    let lightMessage = null;
    let motorMessage = null;

    const onStreamError = () => {
        streamFailed = true;
        clearTimeout(retryTimer);
        // A browser need not fire load for a multipart stream, so the picture is shown again on every try
        // and hidden only by the next error.
        retryTimer = setTimeout(() => {
            streamFailed = false;
            streamSrc = `/stream?t=${Date.now()}`;
        }, 3000);
    };

    const loadStats = async () => {
        try {
            const response = await fetch("/stats.json");
            stats = await response.json();

            const now = performance.now();
            if (last && stats.running && stats.camera_frames >= last.frames) {
                fps = (stats.camera_frames - last.frames) * 1000 / (now - last.time);
            } else {
                fps = null;
            }
            last = stats.running ? {frames: stats.camera_frames, time: now} : null;
        } catch (err) {
            console.error(err.message);
        }
    };

    const put = async (url, body) => {
        const response = await fetch(url, {method: "PUT", body});
        if (!response.ok) throw new Error(await response.text());
        return response.json();
    };

    const toggleLight = async () => {
        lightMessage = null;
        try {
            const {light} = await put(`/light?on=${stats.light ? 0 : 1}`);
            stats = {...stats, light};
        } catch (err) {
            console.error(err.message);
            lightMessage = `Error: ${err.message}`;
        }
    };

    const motor = async (query) => {
        motorMessage = null;
        try {
            const motors = await put(`/motor?${query}`);
            stats = {...stats, motors};
        } catch (err) {
            console.error(err.message);
            motorMessage = `Error: ${err.message}`;
        }
    };

    const zeroMotor = (axis) => {
        if (confirm(`Is ${axis} at its end stop on the "-" side? The travel limits are counted from here.`)) {
            motor(`zero=${axis}`);
        }
    };

    onMount(() => {
        loadStats();
        const timer = setInterval(loadStats, 2000);
        return () => {
            clearInterval(timer);
            clearTimeout(retryTimer);
        };
    });

    // The clipboard API exists only on HTTPS or localhost, and the camera serves plain HTTP.
    const copyUrl = async (event) => {
        const input = event.currentTarget.previousElementSibling;
        try {
            if (navigator.clipboard) {
                await navigator.clipboard.writeText(rtspUrl);
            } else {
                input.select();
                if (!document.execCommand("copy")) throw new Error("copy refused");
            }
            copyMessage = "Copied";
        } catch (err) {
            input.select();
            copyMessage = "Press Ctrl+C";
        }
        setTimeout(() => copyMessage = null, 3000);
    };

    const formatElapsed = (ms) => {
        const seconds = Math.floor(ms / 1000);
        const minutes = Math.floor(seconds / 60);
        return `${minutes}:${String(seconds % 60).padStart(2, "0")}`;
    };

    const viewerNames = {web: "web", rtsp: "RTSP", snapshot: "snapshot"};
</script>

<div class="camera">
    {#if streamFailed}
        <div class="busy">No video, trying again...</div>
    {/if}
    <img src={streamSrc} alt="Camera stream" width="640" height="480" class:hidden={streamFailed}
         onerror={onStreamError}>
</div>

<div class="group">
    <label>
        RTSP<br>
        <input class="mono" value={rtspUrl} readonly size="28">
        <button type="button" onclick={copyUrl}>Copy</button>
        {#if copyMessage}<span>{copyMessage}</span>{/if}
    </label>
</div>

{#if stats && stats.light != null}
    <div class="group">
        <button type="button" onclick={toggleLight}>{stats.light ? "Turn white light off" : "Turn white light on"}</button>
        {#if lightMessage}<span>{lightMessage}</span>{/if}
    </div>
{/if}

{#if stats && stats.dark != null}
    <div class="group">
        Light sensor: {stats.dark ? "dark" : "bright"}
    </div>
{/if}

{#if stats && stats.motors}
    <div class="group">
        {#each [["pan", "Pan"], ["tilt", "Tilt"]] as [axis, label]}
            <div>
                {label}:
                <button type="button" onclick={() => motor(`${axis}=-32`)}>- -</button>
                <button type="button" onclick={() => motor(`${axis}=-8`)}>-</button>
                <button type="button" onclick={() => motor(`${axis}=8`)}>+</button>
                <button type="button" onclick={() => motor(`${axis}=32`)}>+ +</button>
                <button type="button" onclick={() => zeroMotor(axis)}>Set zero</button>
                {#if stats.motors[axis].zeroed}
                    <span>{stats.motors[axis].position} of {stats.motors[axis].range}</span>
                {:else}
                    <span>no limits yet: press "-" until the picture stops moving, then "Set zero"</span>
                {/if}
            </div>
        {/each}
        <button type="button" onclick={() => motor("stop=1")}>Stop</button>
        {#if motorMessage}<span>{motorMessage}</span>{/if}
    </div>
{/if}

{#if stats}
    <div class="group mono">
        <div>Sensor: {stats.sensor ?? "not started yet"}</div>
        {#if stats.running}
            <div>Camera frames: {stats.camera_frames}, lost {stats.camera_lost}{fps != null ? `, ${fps.toFixed(1)} fps` : ""}</div>
            <div>Last frame: {(stats.frame_bytes / 1024).toFixed(1)} KiB</div>
        {:else}
            <div>Camera: off</div>
        {/if}
        <h4>Viewers</h4>
        {#each stats.viewers as v}
            <div>{viewerNames[v.viewer] ?? v.viewer}, {v.peer ?? "unknown address"}: {formatElapsed(v.elapsed_ms)}, {v.frames} frames</div>
        {:else}
            <div>none</div>
        {/each}
    </div>
{/if}

<style>
    .camera {
        display: flex;
        flex-direction: column;
        justify-content: center;
        align-items: center;
    }

    img {
        max-width: 100%;
        height: auto;
    }

    .hidden {
        display: none;
    }

    .busy {
        padding: 2em;
    }

    .group {
        padding: .5em;
        margin: 1em 0;
        background: #eee;
    }

    .mono {
        font-family: monospace;
    }

    h4 {
        margin: .5em 0 0 0;
        font-size: 1em;
        font-weight: normal;
    }
</style>
