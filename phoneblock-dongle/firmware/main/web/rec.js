// Call recordings (#663): the part of the dongle's web UI that only the
// T-Dongle-S3 and the Linux service have. Served at /rec.js (embedded gzipped
// on the S3, a web asset on Linux) and loaded by index.html once /api/status
// reports recording.available — so the 4 MB boards' page carries none of it.
// index.html calls PBRec.status(), PBRec.cell() and PBRec.click(); this file
// uses its t(), esc(), $(), postConfig(), postAction(), refreshAll(),
// convertToAlaw() and playAlaw().
//
// The dongle stores a recording as raw 8 kHz G.711 A-law
// (GET api/recording?seq=N). Browsers do not reliably play A-law, so it is
// decoded here to 16-bit PCM and wrapped in a PCM WAV for an <audio> element;
// the download is that WAV too, which any player opens.
'use strict';

// <rec-lib> (pure; test/rec_js_check.js checks it against audio.c)
// G.711 A-law byte → 16-bit PCM, the ITU-T reference as audio.c
// alaw_to_pcm() implements it.
function recAlawToPcm(a){
  a ^= 0x55;
  const mant = (a & 0x0f) << 4;
  const seg = (a & 0x70) >> 4;
  const mag = seg === 0 ? mant + 8 : (mant + 0x108) << (seg - 1);
  return (a & 0x80) ? mag : -mag;
}

function recDecode(alaw){
  const pcm = new Int16Array(alaw.length);
  for (let i = 0; i < alaw.length; i++) pcm[i] = recAlawToPcm(alaw[i]);
  return pcm;
}

// 16-bit PCM, mono, 8 kHz → a RIFF/WAVE file (format 1 = PCM, 44-byte header).
function recWav(pcm){
  const out = new Uint8Array(44 + pcm.length * 2);
  const v = new DataView(out.buffer);
  const tag = (o, s) => { for (let i = 0; i < 4; i++) out[o + i] = s.charCodeAt(i); };
  tag(0, 'RIFF'); v.setUint32(4, 36 + pcm.length * 2, true); tag(8, 'WAVE');
  tag(12, 'fmt '); v.setUint32(16, 16, true);
  v.setUint16(20, 1, true);          // PCM
  v.setUint16(22, 1, true);          // mono
  v.setUint32(24, 8000, true);       // sample rate
  v.setUint32(28, 16000, true);      // byte rate
  v.setUint16(32, 2, true);          // block align
  v.setUint16(34, 16, true);         // bits per sample
  tag(36, 'data'); v.setUint32(40, pcm.length * 2, true);
  for (let i = 0; i < pcm.length; i++) v.setInt16(44 + 2 * i, pcm[i], true);
  return out;
}

// m:ss
function recLength(s){
  s = Math.max(0, Math.round(s));
  return Math.floor(s / 60) + ':' + String(s % 60).padStart(2, '0');
}
// </rec-lib>

window.PBRec = (() => {
  let playing = 0;        // seq whose recording plays, 0: none
  let audio = null;
  let url = '';
  let prefilled = false;

  // The call table is rebuilt on every poll, so the buttons only carry the
  // seq; which of play / stop shows follows `playing`, here and in cell().
  const sync = () => {
    document.querySelectorAll('button[data-recplay]').forEach(b => {
      b.style.display = Number(b.dataset.recplay) === playing ? 'none' : '';
    });
    document.querySelectorAll('button[data-recstop]').forEach(b => {
      b.style.display = Number(b.dataset.recstop) === playing ? '' : 'none';
    });
  };

  const stop = () => {
    if (audio) { audio.pause(); audio = null; }
    if (url) { URL.revokeObjectURL(url); url = ''; }
    playing = 0;
    sync();
  };

  const wavOf = async (seq) => {
    const r = await fetch('api/recording?seq=' + seq);
    if (!r.ok) throw new Error('HTTP ' + r.status);
    return recWav(recDecode(new Uint8Array(await r.arrayBuffer())));
  };

  const play = async (seq, btn) => {
    stop();
    playing = seq;
    sync();
    try {
      const wav = await wavOf(seq);
      if (playing !== seq) return;          // stopped or replaced meanwhile
      url = URL.createObjectURL(new Blob([wav], {type: 'audio/wav'}));
      audio = new Audio(url);
      audio.onended = stop;
      await audio.play();
    } catch (_){
      stop();
      if (btn) btn.title = t('status.rec.failed');
      alert(t('status.rec.failed'));
    }
  };

  const download = async (seq) => {
    try {
      const wav = await wavOf(seq);
      const a = document.createElement('a');
      a.href = URL.createObjectURL(new Blob([wav], {type: 'audio/wav'}));
      a.download = 'call-' + seq + '.wav';
      document.body.appendChild(a);
      a.click();
      a.remove();
      setTimeout(() => URL.revokeObjectURL(a.href), 10000);
    } catch (_){
      alert(t('status.rec.failed'));
    }
  };

  const remove = async (seq) => {
    if (!confirm(t('status.rec.delete.confirm'))) return;
    if (playing === seq) stop();
    await postAction('api/recording/delete?seq=' + seq);
    refreshAll();   // shows what is left
  };

  // The recording's controls for a row of the call list ('' without one);
  // `canDelete`: not on a read-only start page (#890).
  const cell = (c, canDelete) => {
    if (!c.rec_s || !c.seq) return '';
    const seq = Number(c.seq);
    const btn = (attr, sym, label, hidden) => ' <button class="rowbtn" ' + attr + '="'
      + seq + '" title="' + esc(label) + '" aria-label="' + esc(label) + '"'
      + (hidden ? ' style="display:none"' : '') + '>' + sym + '</button>';
    return '<span class="rec">'
      + btn('data-recplay', '&#9654;', t('status.rec.play'), playing === seq)
      + btn('data-recstop', '&#9632;', t('status.rec.stop'), playing !== seq)
      + ' <span class="muted">' + esc(recLength(c.rec_s)) + '</span>'
      + btn('data-recdl', '&#8681;', t('status.rec.download'), false)
      + (canDelete ? btn('data-recdel', '&#10005;', t('status.rec.delete'), false) : '')
      + '</span>';
  };

  // The call table's delegated click handler; true if it was ours.
  const click = (e) => {
    const b = e.target.closest('button[data-recplay],button[data-recstop],'
                               + 'button[data-recdl],button[data-recdel]');
    if (!b) return false;
    if (b.dataset.recplay) play(Number(b.dataset.recplay), b);
    else if (b.dataset.recstop) stop();
    else if (b.dataset.recdl) download(Number(b.dataset.recdl));
    else remove(Number(b.dataset.recdel));
    return true;
  };

  // The recording notice (#961), below the switch and shown while it is on:
  // played to the caller before the recording starts. Its texts are partly
  // those of the suppressed-number announcement, which works the same way.
  const NOTICE_HTML = () => ''
    + '<div id="recNoticeBox" style="display:none">'
    + '<p class="opt"><label class="check">'
    + '  <input id="recNotice" type="checkbox">'
    + '  <span>' + esc(t('status.rec.notice.toggle')) + '</span></label></p>'
    + '<p class="help">' + esc(t('status.rec.notice.help')) + '</p>'
    + '<p id="recNoticeCurrent" class="muted"></p>'
    + '<p class="actions">'
    + '  <button id="recNoticePlay" class="btn-ghost btn-sm">'
    +   esc(t('status.ann.play')) + '</button>'
    + '  <button id="recNoticeStop" class="btn-ghost btn-sm" style="display:none">'
    +   esc(t('status.ann.stop')) + '</button>'
    + '  <button id="recNoticeReset" class="btn-ghost btn-sm" style="display:none">'
    +   esc(t('status.ann.reset.button')) + '</button>'
    + '</p>'
    + '<label>'
    +   '<span id="recNoticeUploadLabel"></span>'
    +   '<input id="recNoticeFile" type="file" accept="audio/*">'
    + '</label>'
    + '<p class="actions">'
    + '  <button id="recNoticeUpload" class="btn-primary btn-sm" disabled>'
    +   esc(t('status.ann.upload.submit')) + '</button>'
    + '  <span id="recNoticeMsg" class="muted after"></span>'
    + '</p></div>';

  let noticeAudio = null;
  let noticeMaxS = 15;
  let noticeMsgTimer = null;

  const noticeMsg = (text, color) => {
    if (noticeMsgTimer) { clearTimeout(noticeMsgTimer); noticeMsgTimer = null; }
    const el = $('recNoticeMsg');
    el.textContent = text || '';
    el.style.color = color || 'var(--muted)';
  };

  const noticeStop = () => {
    if (noticeAudio) { noticeAudio.pause(); noticeAudio = null; }
    $('recNoticeStop').style.display = 'none';
    $('recNoticePlay').style.display = '';
  };

  const wireNotice = () => {
    const sw = $('recNotice'), fileIn = $('recNoticeFile');
    const upload = $('recNoticeUpload'), reset = $('recNoticeReset');
    const failed = (e) => noticeMsg(
      t('status.ann.upload.error', {msg: (e && e.message) || 'network'}), 'var(--err)');

    sw.onchange = async () => {
      sw.disabled = true;
      try { await postConfig({rec_notice: sw.checked ? '1' : '0'}); } catch (_){}
      sw.disabled = false;
      refreshAll();
    };
    $('recNoticePlay').onclick = async () => {
      noticeMsg('');
      try {
        const r = await fetch('api/recording-notice');
        if (!r.ok) throw new Error('HTTP ' + r.status);
        const alaw = new Uint8Array(await r.arrayBuffer());
        noticeStop();
        noticeAudio = playAlaw(alaw);
        noticeAudio.onended = noticeStop;
        $('recNoticePlay').style.display = 'none';
        $('recNoticeStop').style.display = '';
      } catch (e){ failed(e); }
    };
    $('recNoticeStop').onclick = noticeStop;
    fileIn.onchange = () => { upload.disabled = !fileIn.files.length; };
    upload.onclick = async () => {
      if (!fileIn.files.length) return;
      upload.disabled = true;
      noticeMsg(t('status.ann.upload.converting'));
      try {
        const alaw = await convertToAlaw(fileIn.files[0], noticeMaxS);
        noticeMsg(t('status.ann.upload.uploading'));
        const r = await fetch('api/recording-notice', {
          method: 'POST',
          headers: {'Content-Type': 'application/octet-stream'},
          body: alaw,
        });
        const d = await r.json().catch(() => ({}));
        if (!r.ok || !d.ok) throw new Error(d.message || ('HTTP ' + r.status));
        noticeMsg(t('status.ann.upload.done', {kb: Math.round(alaw.length / 1024)}), 'var(--ok)');
        noticeMsgTimer = setTimeout(() => noticeMsg(''), 4000);
        fileIn.value = '';
        refreshAll();
      } catch (e){ failed(e); }
      upload.disabled = !fileIn.files.length;
    };
    reset.onclick = async () => {
      if (!confirm(t('status.ann.reset.confirm'))) return;
      reset.disabled = true;
      noticeMsg('');
      try {
        const r = await fetch('api/recording-notice/reset', {method: 'POST'});
        if (!r.ok) throw new Error('HTTP ' + r.status);
        refreshAll();
      } catch (e){ failed(e); }
      reset.disabled = false;
    };
  };

  // What would be played, or why there is nothing. In every state without a
  // notice the calls are not recorded, which the text says.
  const noticeText = (r) => {
    const kb = Math.round(r.notice_bytes / 1024);
    if (!r.notice) {
      return [r.notice_custom ? t('status.ann.anon.current.off_custom', {kb})
                              : t('status.ann.anon.current.off'), false];
    }
    if (r.notice_custom) return [t('status.ann.anon.current.custom', {kb}), false];
    if (r.notice_source === 'localized') {
      return [t('status.ann.anon.current.localized', {kb}), false];
    }
    if (r.notice_sync === 'unavailable') return [t('status.rec.notice.unavailable'), true];
    if (r.notice_sync === 'failed') return [t('status.rec.notice.failed'), true];
    return [t('status.rec.notice.pending'), false];
  };

  const noticeStatus = (r) => {
    $('recNoticeBox').style.display = r.enabled === true ? '' : 'none';
    const sw = $('recNotice');
    if (!sw.disabled) sw.checked = r.notice === true;
    noticeMaxS = Math.floor(r.notice_max_bytes / 8000);
    $('recNoticeUploadLabel').textContent = t('status.ann.upload.label', {s: noticeMaxS});
    const [text, caution] = noticeText(r);
    const cur = $('recNoticeCurrent');
    cur.textContent = text;
    cur.classList.toggle('txt-caution', caution);
    $('recNoticeReset').style.display = r.notice_custom ? '' : 'none';
    if (!noticeAudio) $('recNoticePlay').style.display = r.notice_bytes > 0 ? '' : 'none';
  };

  // The switch in the dialog settings, and what the recordings take.
  const status = (r) => {
    const box = $('recSection');
    if (!box) return;
    if (!box.firstChild){
      box.innerHTML = ''
        + '<p class="opt"><label class="check">'
        + '  <input id="recEnabled" type="checkbox">'
        + '  <span>' + esc(t('status.rec.enable')) + '</span></label></p>'
        + '<p class="help">' + esc(t('status.rec.help', {min: Math.round(r.max_s / 60)})) + '</p>'
        + '<p id="recUsage" class="muted status-line"></p>'
        + NOTICE_HTML();
      wireNotice();
      const sw = $('recEnabled');
      sw.onchange = async () => {
        // The notice, once, when it is switched on.
        if (sw.checked && !confirm(t('status.rec.legal'))){
          sw.checked = false;
          return;
        }
        sw.disabled = true;
        try { await postConfig({rec_enabled: sw.checked ? '1' : '0'}); } catch (_){}
        sw.disabled = false;
        refreshAll();
      };
    }
    box.style.display = '';
    const sw = $('recEnabled');
    if (!sw.disabled && (!prefilled || document.activeElement !== sw)) {
      sw.checked = r.enabled === true;
      prefilled = true;
    }
    $('recUsage').textContent = t('status.rec.usage', {
      count: r.count,
      used: (r.used_bytes / 1048576).toFixed(1),
      cap: Math.round(r.cap_bytes / 1048576),
    });
    noticeStatus(r);
  };

  return {status, cell, click};
})();
