package org.reignsstudio.storyland;

import android.content.Context;
import android.content.res.AssetFileDescriptor;
import android.media.AudioAttributes;
import android.media.AudioFocusRequest;
import android.media.AudioManager;
import android.media.MediaPlayer;
import android.os.Handler;
import android.os.Looper;
import android.util.Log;
import java.io.FileInputStream;
import java.io.IOException;
import java.nio.ByteBuffer;
import java.nio.ByteOrder;
import java.nio.channels.FileChannel;
import java.util.Arrays;
import java.util.Calendar;
import java.util.concurrent.atomic.AtomicBoolean;

final class StorylandProgramMusic {
    private final Context context;
    private final AudioManager audioManager;
    private final AudioAttributes attributes;
    private final AudioFocusRequest focusRequest;
    private MediaPlayer player;
    private int track;
    private boolean prepared;
    private boolean foreground;
    private boolean focused;
    private boolean focusRequested;
    private volatile String error = "";
    private final Handler playerHandler = new Handler(Looper.getMainLooper());
    private final AtomicBoolean pulseRequested = new AtomicBoolean();
    private volatile float musicPulse;
    private FileInputStream creditsSamples;
    private long creditsDataOffset;
    private long creditsFrames;
    private int creditsSampleRate;
    private int creditsChannels;
    private int creditsBitsPerSample;
    private int creditsFrameBytes;
    private long lastCreditsFrame = -1;
    private boolean creditsLooped;
    private final Runnable readMusicPulse = () -> {
        pulseRequested.set(false);
        updateMusicPulse();
    };

    private static native float nativeCreditsMusicPulse(byte[] pcm, int sampleRate,
        int channels, int bitsPerSample, int playbackMilliseconds);

    StorylandProgramMusic(Context context) {
        this.context = context;
        audioManager = (AudioManager) context.getSystemService(Context.AUDIO_SERVICE);
        attributes = new AudioAttributes.Builder()
            .setUsage(AudioAttributes.USAGE_GAME)
            .setContentType(AudioAttributes.CONTENT_TYPE_MUSIC)
            .build();
        focusRequest = new AudioFocusRequest.Builder(AudioManager.AUDIOFOCUS_GAIN_TRANSIENT)
            .setAudioAttributes(attributes)
            .setWillPauseWhenDucked(true)
            .setOnAudioFocusChangeListener(change -> {
                focused = change == AudioManager.AUDIOFOCUS_GAIN;
                if (player == null || !prepared) return;
                try {
                    if (focused && foreground) player.start();
                    else {
                        musicPulse = 0;
                        if (player.isPlaying()) player.pause();
                    }
                } catch (IllegalStateException exception) {
                    fail("Music playback stopped: " + exception.getMessage());
                }
            }, playerHandler).build();
    }

    String error() { return error; }

    float pulse() {
        if (Looper.myLooper() == Looper.getMainLooper()) updateMusicPulse();
        else if (pulseRequested.compareAndSet(false, true) && !playerHandler.post(readMusicPulse))
            pulseRequested.set(false);
        return musicPulse;
    }

    void play(int requestedTrack) {
        if (requestedTrack == track) return;
        stop();
        track = requestedTrack;
        error = "";
        if (track == 0) return;
        Calendar date = Calendar.getInstance();
        if (date.get(Calendar.MONTH) == Calendar.NOVEMBER && date.get(Calendar.DAY_OF_MONTH) == 11) return;
        String asset;
        if (track == 1) asset = "music/reigns_intro.mp3";
        else if (track == 2) asset = "music/special_thanks.mp3";
        else { fail("Unknown interface music track."); return; }
        if (track == 2) {
            try { openCreditsSamples(); }
            catch (IOException | RuntimeException exception) {
                closeCreditsSamples();
                error = "Could not read the credits music for the animation.";
                Log.e("Storyland", error, exception);
            }
        }
        MediaPlayer opening = new MediaPlayer();
        player = opening;
        try (AssetFileDescriptor file = context.getAssets().openFd(asset)) {
            opening.setAudioAttributes(attributes);
            opening.setDataSource(file.getFileDescriptor(), file.getStartOffset(), file.getLength());
            opening.setLooping(track == 2);
            opening.setOnPreparedListener(ready -> {
                if (ready != player) return;
                prepared = true;
                updatePlayback();
            });
            opening.setOnErrorListener((failed, what, extra) -> {
                if (failed == player) fail("Music decoder error " + what + " / " + extra + ".");
                return true;
            });
            opening.prepareAsync();
        } catch (IOException | RuntimeException exception) {
            fail("Could not play bundled music: " + exception.getMessage());
        }
    }

    void setForeground(boolean value) {
        foreground = value;
        if (!foreground) {
            musicPulse = 0;
            if (player != null && prepared) {
                try { if (player.isPlaying()) player.pause(); }
                catch (IllegalStateException exception) { fail("Music pause failed: " + exception.getMessage()); }
            }
            abandonFocus();
        } else updatePlayback();
    }

    private void updatePlayback() {
        if (!foreground || player == null || !prepared) return;
        if (!focusRequested && audioManager != null) {
            focusRequested = true;
            focused = audioManager.requestAudioFocus(focusRequest) == AudioManager.AUDIOFOCUS_REQUEST_GRANTED;
        }
        if (audioManager == null) focused = true;
        if (!focused) return;
        try { player.start(); }
        catch (IllegalStateException exception) { fail("Music playback failed: " + exception.getMessage()); }
    }

    private void abandonFocus() {
        if (focusRequested && audioManager != null) audioManager.abandonAudioFocusRequest(focusRequest);
        focusRequested = false;
        focused = false;
    }

    private static void readFully(FileChannel channel, long offset, ByteBuffer destination) throws IOException {
        while (destination.hasRemaining()) {
            int count = channel.read(destination, offset);
            if (count <= 0) throw new IOException("Credits audio ended before the requested samples.");
            offset += count;
        }
    }

    private static ByteBuffer readHeader(FileChannel channel, long offset, int length) throws IOException {
        ByteBuffer bytes = ByteBuffer.allocate(length).order(ByteOrder.LITTLE_ENDIAN);
        readFully(channel, offset, bytes);
        bytes.flip();
        return bytes;
    }

    private void openCreditsSamples() throws IOException {
        closeCreditsSamples();
        AssetFileDescriptor asset = context.getAssets().openFd("music/special_thanks.wav");
        try {
            long start = asset.getStartOffset();
            long length = asset.getLength();
            if (start < 0 || length < 44) throw new IOException("Credits WAV header is missing.");
            creditsSamples = asset.createInputStream();
            FileChannel channel = creditsSamples.getChannel();
            ByteBuffer header = readHeader(channel, start, 12);
            if (header.getInt(0) != 0x46464952 || header.getInt(8) != 0x45564157)
                throw new IOException("Credits samples are not a RIFF/WAVE file.");
            long end = (header.getInt(4) & 0xFFFFFFFFL) + 8;
            if (end < 44 || end > length) throw new IOException("Credits WAV is incomplete.");
            long dataOffset = -1;
            long dataBytes = 0;
            boolean formatFound = false;
            for (long offset = 12; offset <= end - 8;) {
                ByteBuffer chunk = readHeader(channel, start + offset, 8);
                long chunkBytes = chunk.getInt(4) & 0xFFFFFFFFL;
                long payload = offset + 8;
                if (chunkBytes > end - payload) throw new IOException("Credits WAV chunk is incomplete.");
                if (chunk.getInt(0) == 0x20746D66 && !formatFound) {
                    if (chunkBytes < 16) throw new IOException("Credits WAV format is incomplete.");
                    ByteBuffer format = readHeader(channel, start + payload, 16);
                    creditsChannels = format.getShort(2) & 0xFFFF;
                    creditsSampleRate = format.getInt(4);
                    creditsFrameBytes = format.getShort(12) & 0xFFFF;
                    creditsBitsPerSample = format.getShort(14) & 0xFFFF;
                    if (format.getShort(0) != 1 || creditsChannels < 1 || creditsChannels > 2 ||
                        creditsSampleRate < 8000 || creditsSampleRate > 192000 ||
                        (creditsBitsPerSample != 8 && creditsBitsPerSample != 16) ||
                        creditsFrameBytes != creditsChannels * (creditsBitsPerSample / 8) ||
                        (format.getInt(8) & 0xFFFFFFFFL) != (long)creditsSampleRate * creditsFrameBytes)
                        throw new IOException("Credits WAV does not contain supported PCM samples.");
                    formatFound = true;
                } else if (chunk.getInt(0) == 0x61746164 && dataOffset < 0) {
                    dataOffset = start + payload;
                    dataBytes = chunkBytes;
                }
                if (formatFound && dataOffset >= 0) break;
                offset = payload + chunkBytes + (chunkBytes & 1);
            }
            if (!formatFound || dataOffset < 0 || dataBytes == 0 || dataBytes % creditsFrameBytes != 0)
                throw new IOException("Credits WAV sample range is invalid.");
            creditsDataOffset = dataOffset;
            creditsFrames = dataBytes / creditsFrameBytes;
        } catch (IOException | RuntimeException exception) {
            if (creditsSamples == null) asset.close();
            else closeCreditsSamples();
            throw exception;
        }
    }

    private void updateMusicPulse() {
        musicPulse = 0;
        if (track != 2 || player == null || !prepared || !foreground || !focused || creditsSamples == null)
            return;
        try {
            if (!player.isPlaying()) return;
            long frame = Math.max(0, player.getCurrentPosition()) * (long)creditsSampleRate / 1000;
            if (frame >= creditsFrames) return;
            if (lastCreditsFrame >= 0 && frame < lastCreditsFrame) creditsLooped = true;
            lastCreditsFrame = frame;
            int historyFrames = (int)Math.min(creditsFrames - 1, (long)creditsSampleRate * 220 / 1000);
            int frames = historyFrames + 1;
            byte[] samples = new byte[frames * creditsFrameBytes];
            if (creditsBitsPerSample == 8) Arrays.fill(samples, (byte)128);
            long first = frame - historyFrames;
            int destination = 0;
            if (first < 0 && !creditsLooped) {
                destination = (int)-first * creditsFrameBytes;
                frames -= (int)-first;
                first = 0;
            } else first = Math.floorMod(first, creditsFrames);
            int firstFrames = (int)Math.min(frames, creditsFrames - first);
            int firstBytes = firstFrames * creditsFrameBytes;
            FileChannel channel = creditsSamples.getChannel();
            readFully(channel, creditsDataOffset + first * creditsFrameBytes,
                ByteBuffer.wrap(samples, destination, firstBytes));
            if (firstFrames < frames)
                readFully(channel, creditsDataOffset,
                    ByteBuffer.wrap(samples, destination + firstBytes, (frames - firstFrames) * creditsFrameBytes));
            int position = (int)((long)historyFrames * 1000 / creditsSampleRate);
            musicPulse = nativeCreditsMusicPulse(samples, creditsSampleRate, creditsChannels,
                creditsBitsPerSample, position);
        } catch (IOException | RuntimeException exception) {
            closeCreditsSamples();
            error = "Could not read the credits music for the animation.";
            Log.e("Storyland", error, exception);
        }
    }

    private void closeCreditsSamples() {
        musicPulse = 0;
        if (creditsSamples != null) {
            try { creditsSamples.close(); }
            catch (IOException exception) { Log.w("Storyland", "Could not close the credits samples.", exception); }
            creditsSamples = null;
        }
        creditsDataOffset = creditsFrames = 0;
        creditsSampleRate = creditsChannels = creditsBitsPerSample = creditsFrameBytes = 0;
        lastCreditsFrame = -1;
        creditsLooped = false;
    }

    private void fail(String reason) {
        error = reason;
        Log.e("Storyland", reason);
        stop();
    }

    void stop() {
        playerHandler.removeCallbacks(readMusicPulse);
        pulseRequested.set(false);
        closeCreditsSamples();
        if (player != null) {
            player.setOnPreparedListener(null);
            player.setOnErrorListener(null);
            player.release();
            player = null;
        }
        prepared = false;
        track = 0;
        abandonFocus();
    }
}
