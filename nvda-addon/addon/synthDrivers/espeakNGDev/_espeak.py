# A part of NonVisual Desktop Access (NVDA)
# Copyright (C) 2007-2026 NV Access Limited, Peter Vágner
# This file is covered by the GNU General Public License.
# Adapted from NVDA 2026.3.2 for eSpeak NG Development.
# https://github.com/nvaccess/nvda/blob/release-2026.3.2/copying.txt

import ctypes
import os
import queue
import threading
from ctypes import (
	CFUNCTYPE,
	POINTER,
	Structure,
	Union,
	byref,
	c_byte,
	c_char,
	c_char_p,
	c_int,
	c_short,
	c_uint,
	c_void_p,
	cdll,
	sizeof,
)

import config
import nvwave
from logHandler import log
from speechXml import toXmlLang

_directory = os.path.dirname(os.path.abspath(__file__))
_library = os.path.join(_directory, "espeak-ng-dev.dll")
_data = os.path.join(_directory, "espeak-ng-data")


def isAvailable():
	return os.path.isfile(_library) and os.path.isfile(os.path.join(_data, "phondata"))


def _shortPath(path):
	# A short name may be unavailable, for example on volumes with 8.3 disabled.
	getShortPath = ctypes.WinDLL("kernel32", use_last_error=True).GetShortPathNameW
	getShortPath.argtypes = (ctypes.c_wchar_p, ctypes.c_wchar_p, ctypes.c_uint)
	getShortPath.restype = ctypes.c_uint
	buffer = ctypes.create_unicode_buffer(260)
	length = getShortPath(path, buffer, len(buffer))
	if not length:
		raise ctypes.WinError(ctypes.get_last_error())
	if length >= len(buffer):
		raise OSError("eSpeak NG data path is too long")
	return buffer.value


def _windowsDataPath(path, encoding="mbcs"):
	# eSpeak opens data with narrow CRT functions and enumerates voices with
	# FindFirstFileA. Python's Windows filesystem encoding is normally UTF-8.
	def encode(name):
		try:
			encoded = name.encode(encoding)
			if encoded.decode(encoding) == name and len(encoded) + len(b"/espeak-ng-data") < 260:
				return encoded
		except UnicodeError:
			return None

	encoded = encode(path) or encode(_shortPath(path))
	if encoded is None:
		raise OSError("Cannot represent the eSpeak NG data path in the Windows code page")
	return encoded


_speechLock = threading.Lock()
_generation = 0
_activeGeneration = None
onIndexReached = None
bgThread = None
bgQueue = None
player = None
espeakDLL = None
#: Keeps count of the number of bytes pushed for the current utterance.
#: This is necessary because index positions are given as ms since the start of the utterance.
_numBytesPushed = 0

# Parameter bounds
# maxRate set to 449 to avoid triggering sonic at rate = 100% when rate boost is off.
# See https://github.com/espeak-ng/espeak-ng/issues/131
minRate = 80
maxRate = 449
minPitch = 0
maxPitch = 99

# Constants from espeak-ng/speak_lib.h
espeakEVENT_LIST_TERMINATED = 0
espeakEVENT_MARK = 3
AUDIO_OUTPUT_SYNCHRONOUS = 2
espeakCHARS_UTF8 = 1
espeakSSML = 0x10
espeakPHONEMES = 0x100
espeakRATE = 1
espeakVOLUME = 2
espeakPITCH = 3
espeakRANGE = 4
espeakUNKNOWN_CHARACTERS = 11
UNKNOWN_MODES = {"detailed": 0, "compact": 1, "silent": 2}
EE_OK = 0
# eSpeak initialization flags
espeakINITIALIZE_DONT_EXIT = 0x8000


class espeak_EVENT_id(Union):
	_fields_ = [
		("number", c_int),
		("name", c_char_p),
		("string", c_char * 8),
	]


class espeak_EVENT(Structure):
	_fields_ = [
		("type", c_int),
		("unique_identifier", c_uint),
		("text_position", c_int),
		("length", c_int),
		("audio_position", c_int),
		("sample", c_int),
		("user_data", c_void_p),
		("id", espeak_EVENT_id),
	]


class espeak_VOICE(Structure):
	_fields_ = [
		("name", c_char_p),
		("languages", c_char_p),
		("identifier", c_char_p),
		("gender", c_byte),
		("age", c_byte),
		("variant", c_byte),
		("xx1", c_byte),
		("score", c_int),
		("spare", c_void_p),
	]


# constants that can be returned by espeak_callback
CALLBACK_CONTINUE_SYNTHESIS = 0
CALLBACK_ABORT_SYNTHESIS = 1


def encodeEspeakString(text):
	return text.encode("utf8")


def decodeEspeakString(data):
	return data.decode("utf8")


t_espeak_callback = CFUNCTYPE(c_int, c_void_p, c_int, POINTER(espeak_EVENT))


def _notify(generation, index):
	if generation == _generation:
		onIndexReached(index)


@t_espeak_callback
def callback(wav, numsamples, event):
	try:
		global _numBytesPushed
		generation = _activeGeneration
		if generation != _generation:
			return CALLBACK_ABORT_SYNTHESIS
		indexes = []
		for e in event:
			if e.type == espeakEVENT_MARK:
				indexNum = int(decodeEspeakString(e.id.name))
				# e.audio_position is ms since the start of this utterance.
				# Convert to bytes since the start of the utterance.
				indexByte = e.audio_position * player.samplesPerSec // 1000 * sizeof(c_short)
				# Subtract bytes in the utterance that have already been handled
				# to give us the byte offset into the samples for this callback.
				indexByte -= _numBytesPushed
				indexes.append((indexNum, indexByte))
			elif e.type == espeakEVENT_LIST_TERMINATED:
				break
		if not wav:
			player.idle()
			_notify(generation, None)
			return CALLBACK_CONTINUE_SYNTHESIS
		prevByte = 0
		length = numsamples * sizeof(c_short)
		for indexNum, indexByte in indexes:
			# Sometimes, rate boost can result in spurious index values.
			if indexByte < prevByte:
				indexByte = prevByte
			elif indexByte > length:
				indexByte = length
			player.feed(
				c_void_p(wav + prevByte),
				size=indexByte - prevByte,
				onDone=lambda indexNum=indexNum: _notify(generation, indexNum),
			)
			prevByte = indexByte
			if generation != _generation:
				return CALLBACK_ABORT_SYNTHESIS
		player.feed(c_void_p(wav + prevByte), size=length - prevByte)
		_numBytesPushed += length
		return CALLBACK_CONTINUE_SYNTHESIS
	except Exception:
		log.exception("eSpeak NG Development callback")
		return CALLBACK_ABORT_SYNTHESIS


class BgThread(threading.Thread):
	def __init__(self):
		super().__init__(name=f"{self.__class__.__module__}.{self.__class__.__qualname__}")
		self.daemon = True

	def run(self):
		while True:
			func, args, kwargs = bgQueue.get()
			if not func:
				break
			try:
				func(*args, **kwargs)
			except Exception:
				log.error("Error running function from queue", exc_info=True)
			bgQueue.task_done()


def _execWhenDone(func, *args, mustBeAsync=False, **kwargs):
	if mustBeAsync or bgQueue.unfinished_tasks != 0:
		# Either this operation must be asynchronous or There is still an operation in progress.
		# Therefore, run this asynchronously in the background thread.
		bgQueue.put((func, args, kwargs))
	else:
		func(*args, **kwargs)


def _speak(text, generation):
	global _activeGeneration, _numBytesPushed
	if generation != _generation:
		return
	# Restore parameters that interrupted SSML may have left in effect.
	# Cancel releases the GIL, so stop() can invalidate this utterance here.
	espeakDLL.espeak_ng_Cancel()
	with _speechLock:
		if generation != _generation:
			return
		_activeGeneration = generation
	_numBytesPushed = 0
	text = text.encode("utf8", errors="ignore")
	flags = espeakCHARS_UTF8 | espeakSSML | espeakPHONEMES
	return espeakDLL.espeak_Synth(text, 0, 0, 0, 0, flags, byref(c_uint()), None)


def speak(text):
	with _speechLock:
		_execWhenDone(_speak, text, _generation, mustBeAsync=True)


def stop():
	# Invalidate queued and in-flight speech, retaining queued parameter changes.
	global _generation
	with _speechLock:
		_generation += 1
	player.stop()


def pause(switch):
	player.pause(switch)


def setParameter(param, value, relative):
	_execWhenDone(espeakDLL.espeak_SetParameter, param, value, relative)


def getParameter(param, current):
	return espeakDLL.espeak_GetParameter(param, current)


def getVoiceList():
	voices = espeakDLL.espeak_ListVoices(None)
	voiceList = []
	for voice in voices:
		if not voice:
			break
		voiceList.append(voice.contents)
	return voiceList


def getCurrentVoice():
	voice = espeakDLL.espeak_GetCurrentVoice()
	if voice:
		return voice.contents
	else:
		return None


def _setVoiceAndVariant(voice=None, variant=None):
	v = getCurrentVoice()
	res = decodeEspeakString(v.identifier).split("+")
	if not voice:
		voice = res[0]
	if not variant:
		if len(res) == 2:
			variant = res[1]
		else:
			variant = "none"
	if variant == "none":
		espeakDLL.espeak_SetVoiceByName(encodeEspeakString(voice))
	else:
		try:
			espeakDLL.espeak_SetVoiceByName(encodeEspeakString("%s+%s" % (voice, variant)))  # noqa: UP031
		except RuntimeError:
			espeakDLL.espeak_SetVoiceByName(encodeEspeakString(voice))


def setVoiceAndVariant(voice=None, variant=None):
	_execWhenDone(_setVoiceAndVariant, voice=voice, variant=variant)


def _setVoiceByLanguage(lang):
	v = espeak_VOICE()
	lang = toXmlLang(lang)
	v.languages = encodeEspeakString(lang)
	try:
		espeakDLL.espeak_SetVoiceByProperties(byref(v))
	except RuntimeError:
		v.languages = encodeEspeakString("en")
		espeakDLL.espeak_SetVoiceByProperties(byref(v))


def setVoiceByLanguage(lang):
	_execWhenDone(_setVoiceByLanguage, lang)


def espeak_errcheck(res, func, args):
	if res != EE_OK:
		raise RuntimeError("%s: code %d" % (func.__name__, res))  # noqa: UP031
	return res


def initialize(indexCallback=None):
	"""
	@param indexCallback: A function which is called when eSpeak reaches an index.
		It is called with one argument:
		the number of the index or C{None} when speech stops.
	"""
	global espeakDLL, bgThread, bgQueue, player, onIndexReached
	if not isAvailable():
		raise OSError("Missing eSpeak NG Development engine or data")
	dataPath = _windowsDataPath(_directory) if os.name == "nt" else os.fsencode(_directory)
	espeakDLL = cdll.LoadLibrary(_library)
	espeakDLL.espeak_SetSynthCallback.argtypes = (t_espeak_callback,)
	espeakDLL.espeak_SetSynthCallback.restype = None
	espeakDLL.espeak_Info.restype = c_char_p
	espeakDLL.espeak_Synth.errcheck = espeak_errcheck
	espeakDLL.espeak_SetVoiceByName.errcheck = espeak_errcheck
	espeakDLL.espeak_SetVoiceByProperties.errcheck = espeak_errcheck
	espeakDLL.espeak_SetParameter.errcheck = espeak_errcheck
	espeakDLL.espeak_Terminate.errcheck = espeak_errcheck
	espeakDLL.espeak_ListVoices.restype = POINTER(POINTER(espeak_VOICE))
	espeakDLL.espeak_GetCurrentVoice.restype = POINTER(espeak_VOICE)
	espeakDLL.espeak_SetVoiceByName.argtypes = (c_char_p,)
	sampleRate = espeakDLL.espeak_Initialize(
		AUDIO_OUTPUT_SYNCHRONOUS,
		300,
		dataPath,
		# #10607: ensure espeak does not exit NVDA's process on errors such as the espeak path being invalid.
		espeakINITIALIZE_DONT_EXIT,
	)
	if sampleRate <= 0:
		raise OSError(
			f"espeak_Initialize failed with code {sampleRate}. Given Espeak data path of {_directory}",
		)
	try:
		player = nvwave.WavePlayer(
			channels=1,
			samplesPerSec=sampleRate,
			bitsPerSample=16,
			outputDevice=config.conf["audio"]["outputDevice"],
		)
		onIndexReached = indexCallback
		espeakDLL.espeak_SetSynthCallback(callback)
		bgQueue = queue.Queue()
		bgThread = BgThread()
		bgThread.start()
	except Exception:
		espeakDLL.espeak_Terminate()
		if player is not None:
			player.close()
		player = espeakDLL = onIndexReached = None
		raise


def terminate():
	global bgThread, bgQueue, player, espeakDLL, onIndexReached
	stop()
	bgQueue.put((None, None, None))
	bgThread.join()
	espeakDLL.espeak_Terminate()
	bgThread = None
	bgQueue = None
	player.close()
	player = None
	espeakDLL = None
	onIndexReached = None


def info():
	# Python 3.8: a path string must be specified, a NULL is fine when what we need is version string.
	return espeakDLL.espeak_Info(None).decode()


def getVariantDict():
	variantDir = os.path.join(_data, "voices", "!v")
	variants = {"none": pgettext("espeakVarient", "none")}  # noqa: F821 (NVDA builtin)
	for fileName in sorted(os.listdir(variantDir)):
		# Match NVDA's decoding of legacy variant files.
		try:
			with open(os.path.join(variantDir, fileName), encoding="latin-1") as file:
				for line in file:
					if line.startswith("name "):
						variants[fileName] = line[5:].strip()
						break
		except OSError:
			log.exception("Could not read eSpeak variant %s", fileName)
	return variants
