"""Exercise the real driver and library with a headless NVDA interface."""

import ctypes
import logging
import os
import sys
import unittest
from collections import namedtuple
from pathlib import Path
from threading import Event
from types import SimpleNamespace
from unittest.mock import Mock, patch


class Player:
	def __init__(self, *, samplesPerSec, **kwargs):
		self.samplesPerSec = samplesPerSec
		self.audio = bytearray()
		self.stop = Mock()
		self.pause = Mock()
		self.idle = Mock()
		self.close = Mock()

	def feed(self, data, size, onDone=None):
		if size < 0 or size % 2:
			raise ValueError("Invalid 16-bit audio chunk")
		self.audio.extend(ctypes.string_at(data, size))
		if onDone:
			onDone()


class BaseSynth:
	# NVDA normally derives these properties from _get_* and _set_* methods.
	def __init_subclass__(cls):
		for name in (
			"rate",
			"rateBoost",
			"acceleration",
			"pitch",
			"inflection",
			"volume",
			"variant",
			"voice",
		):
			setattr(cls, name, property(getattr(cls, "_get_" + name), getattr(cls, "_set_" + name)))

	language = "ru"
	availableLanguages = {"en-gb", "fr-fr", "ru"}
	VoiceSetting = VariantSetting = RateSetting = RateBoostSetting = Mock()
	PitchSetting = InflectionSetting = VolumeSetting = Mock()

	@staticmethod
	def _paramToPercent(value, low, high):
		return round(100 * (value - low) / (high - low))

	@staticmethod
	def _percentToParam(value, low, high):
		return round(low + value * (high - low) / 100)


commands = SimpleNamespace(
	IndexCommand=namedtuple("IndexCommand", "index"),
	CharacterModeCommand=namedtuple("CharacterModeCommand", "state"),
	LangChangeCommand=namedtuple("LangChangeCommand", "lang"),
	BreakCommand=namedtuple("BreakCommand", "time"),
	PitchCommand=namedtuple("PitchCommand", "multiplier"),
	RateCommand=namedtuple("RateCommand", "multiplier"),
	VolumeCommand=namedtuple("VolumeCommand", "multiplier"),
	PhonemeCommand=namedtuple("PhonemeCommand", "ipa text"),
)
handler = SimpleNamespace(
	SynthDriver=BaseSynth,
	VoiceInfo=namedtuple("VoiceInfo", "id name language", defaults=[None]),
	synthIndexReached=Mock(),
	synthDoneSpeaking=Mock(),
)


def driver_setting(id, label, *, availableInSettingsRing, defaultVal):
	return SimpleNamespace(
		id=id, displayName=label, availableInSettingsRing=availableInSettingsRing, defaultVal=defaultVal
	)


def load_driver(root):
	modules = {
		"autoSettingsUtils.driverSetting": SimpleNamespace(DriverSetting=driver_setting),
		"autoSettingsUtils.utils": SimpleNamespace(
			StringParameterInfo=namedtuple("StringParameterInfo", "id displayName")
		),
		"addonHandler": SimpleNamespace(
			initTranslation=Mock(), getCodeAddon=lambda: SimpleNamespace(manifest={"version": "test"})
		),
		"config": SimpleNamespace(conf={"audio": {"outputDevice": "test"}}),
		"languageHandler": SimpleNamespace(
			getLanguage=lambda: "ru", stripLocaleFromLangCode=lambda s: s.split("-")[0]
		),
		"logHandler": SimpleNamespace(log=logging.getLogger("test")),
		"nvwave": SimpleNamespace(WavePlayer=Player),
		"speech.commands": commands,
		"speech.types": SimpleNamespace(SpeechSequence=list),
		"speechXml": SimpleNamespace(toXmlLang=lambda s: s.replace("_", "-")),
		"synthDriverHandler": handler,
	}
	with (
		patch.dict(sys.modules, modules),
		patch.object(sys, "path", [str(root), *sys.path]),
		patch("builtins._", lambda text: text, create=True),
	):
		from synthDrivers import espeakNGDev
	return espeakNGDev


class DriverTests(unittest.TestCase):
	def test_commands(self):
		synth = object.__new__(driver.SynthDriver)
		synth._language = "ru"
		synth._rate = 100
		with patch.object(engine, "speak") as speak, patch.object(engine, "getParameter", return_value=449):
			synth.speak(
				[
					commands.IndexCommand(7),
					"\x01<x>[[",
					commands.CharacterModeCommand(True),
					"a",
					commands.CharacterModeCommand(False),
					commands.BreakCommand(80),
					commands.LangChangeCommand("en"),
					"hello",
					commands.LangChangeCommand(None),
					commands.PitchCommand(1.25),
					"тест",
					commands.PitchCommand(1),
				]
			)
			speak.assert_called_once_with(
				'<mark name="7" />&lt;x&gt; [ [<say-as interpret-as="characters">a</say-as>'
				'<break time="80ms" /><voice xml:lang="en-gb">hello</voice>'
				'<voice xml:lang="ru"><prosody pitch="125%">тест</prosody></voice>'
			)

	def test_method_in_settings_ring(self):
		setting = next(s for s in driver.SynthDriver.supportedSettings if s.id == "acceleration")
		self.assertTrue(setting.availableInSettingsRing)
		self.assertEqual(setting.defaultVal, "sonic")
		choices = getattr(driver.SynthDriver, f"available{setting.id.capitalize()}s")
		self.assertEqual(
			[(v.id, v.displayName) for v in choices.values()], [("sonic", "Sonic"), ("native", "Native")]
		)

	def test_missing_engine(self):
		with patch.object(engine, "_library", "missing-engine.dll"):
			self.assertFalse(driver.SynthDriver.check())
			with self.assertRaises(OSError):
				engine.initialize()

	def test_windows_profile_path(self):
		with patch.object(engine, "_shortPath", return_value=r"C:\Users\USER~1") as short:
			self.assertEqual(engine._windowsDataPath(r"C:\Users\Jörg", "cp1252"), b"C:\\Users\\J\xf6rg")
			short.assert_not_called()
			self.assertEqual(engine._windowsDataPath(r"C:\Users\Алекс", "cp1252"), rb"C:\Users\USER~1")
			short.return_value = r"C:\Users\Алекс"
			with self.assertRaises(OSError):
				engine._windowsDataPath(short.return_value, "cp1252")


class EngineTests(unittest.TestCase):
	def setUp(self):
		handler.synthDoneSpeaking.reset_mock(side_effect=True)
		handler.synthIndexReached.reset_mock(side_effect=True)
		self.assertTrue(driver.SynthDriver.check())
		self.synth = driver.SynthDriver()
		self.addCleanup(self.close_synth)
		self.player = engine.player

	def close_synth(self):
		if engine.bgThread is not None:
			self.synth.terminate()

	def test_voice_settings_and_rate_boost(self):
		self.assertEqual(self.synth.name, "espeakNGDev")
		data = ctypes.c_char_p()
		engine.espeakDLL.espeak_Info(ctypes.byref(data))
		path = data.value.decode("mbcs") if os.name == "nt" else os.fsdecode(data.value)
		self.assertTrue(Path(path).samefile(engine._data))
		self.assertIn("ru", self.synth._getAvailableVoices())
		self.assertIn("max", self.synth._getAvailableVariants())
		self.synth.voice = "ru"
		self.assertTrue(engine.getCurrentVoice().identifier.endswith(b"ru+max"))
		self.synth.variant = "none"
		self.assertTrue(engine.getCurrentVoice().identifier.endswith(b"ru"))
		self.synth.rate = 100
		self.assertEqual(engine.getParameter(engine.espeakRATE, 1), 449)
		self.synth.rateBoost = True
		self.assertEqual(engine.getParameter(engine.espeakRATE, 1), 449 * 3)
		self.synth.rateBoost = False
		self.assertEqual(self.synth.rate, 100)
		self.synth.volume = 73
		self.assertEqual(self.synth.volume, 73)

	def test_reopen_after_audio_failure(self):
		self.synth.terminate()
		self.player.close.assert_called_once()
		with patch.object(engine.nvwave, "WavePlayer", side_effect=OSError("audio unavailable")):
			with self.assertRaises(OSError):
				driver.SynthDriver()
		self.assertIsNone(engine.espeakDLL)
		self.assertIsNone(engine.player)
		self.synth = driver.SynthDriver()
		self.assertTrue(engine.bgThread.is_alive())

	def test_fast_speech_method(self):
		self.assertEqual(self.synth.acceleration, "sonic")
		self.assertEqual(engine.getParameter(engine.espeakUSE_SONIC, 1), 1)
		self.synth.rate = 60
		self.synth.rateBoost = True
		rate = engine.getParameter(engine.espeakRATE, 1)
		self.assertGreater(rate, 450)
		lengths = []
		for method in ("native", "sonic", "native"):
			self.synth.acceleration = method
			self.assertEqual(self.synth.acceleration, method)
			self.player.audio.clear()
			self.synth.speak(["Откройте список файлов и перейдите к следующему элементу."])
			engine.bgQueue.join()
			self.assertTrue(any(self.player.audio))
			lengths.append(len(self.player.audio))
			self.assertEqual(engine.getParameter(engine.espeakUSE_SONIC, 1), int(method == "sonic"))
			self.assertEqual(engine.getParameter(engine.espeakRATE, 1), rate)
		self.assertLess(lengths[1], min(lengths[0], lengths[2]))
		self.synth.rateBoost = False
		self.assertEqual(self.synth.acceleration, "native")
		self.synth.acceleration = "invalid"
		self.assertEqual(self.synth.acceleration, "sonic")

	def test_audio_and_indexes(self):
		for boost in (False, True):
			with self.subTest(boost=boost):
				self.player.audio.clear()
				events = []
				handler.synthIndexReached.notify.side_effect = lambda synth, index: events.append(index)
				handler.synthDoneSpeaking.notify.side_effect = lambda synth: events.append(None)
				self.synth.rate = 60
				self.synth.rateBoost = boost
				self.synth.speak([commands.IndexCommand(1), "один ", commands.IndexCommand(2), "два"])
				engine.bgQueue.join()
				self.assertEqual(events, [1, 2, None])
				self.assertTrue(any(self.player.audio))

	def test_cancel_before_first_callback(self):
		started, resume = Event(), Event()
		cancel = engine.espeakDLL.espeak_ng_Cancel

		def block():
			started.set()
			resume.wait(5)
			return cancel()

		with patch.object(engine.espeakDLL, "espeak_ng_Cancel", block):
			try:
				self.synth.speak(["отменить"])
				self.assertTrue(started.wait(5))
				self.synth.cancel()
			finally:
				resume.set()
			engine.bgQueue.join()
		self.assertFalse(self.player.audio)
		handler.synthDoneSpeaking.notify.assert_not_called()
		self.synth.speak(["продолжить"])
		engine.bgQueue.join()
		self.assertTrue(any(self.player.audio))

	def test_cancel_during_playback(self):
		started, resume = Event(), Event()
		feed = self.player.feed

		def block(*args, **kwargs):
			started.set()
			resume.wait(5)
			feed(*args, **kwargs)

		self.synth.pause(True)
		self.player.pause.assert_called_once_with(True)
		self.synth.pause(False)
		with patch.object(self.player, "feed", block):
			try:
				self.synth.speak(["длинная фраза " * 50])
				self.assertTrue(started.wait(5))
				self.synth.speak([commands.IndexCommand(5), "отменить"])
				self.synth.volume = 60
				self.synth.acceleration = "native"
				self.assertEqual(self.synth.acceleration, "native")
				self.synth.cancel()
				self.player.stop.assert_called_once()
			finally:
				resume.set()
			engine.bgQueue.join()
		handler.synthIndexReached.notify.assert_not_called()
		self.assertEqual(self.synth.volume, 60)
		self.assertEqual(engine.getParameter(engine.espeakUSE_SONIC, 1), 0)
		self.synth.speak(["продолжить"])
		engine.bgQueue.join()
		handler.synthDoneSpeaking.notify.assert_called_once_with(synth=self.synth)


if __name__ == "__main__":
	driver = load_driver(Path(sys.argv.pop(1)).resolve())
	engine = driver._espeak
	engine.pgettext = lambda context, text: text
	if sys.argv[1:2] == ["--native"]:
		# Use a host library and its data when exercising the driver on Linux.
		del sys.argv[1]
		engine._library = str(Path(sys.argv.pop(1)).resolve())
		engine._directory = str(Path(sys.argv.pop(1)).resolve())
		engine._data = str(Path(engine._directory) / "espeak-ng-data")
	unittest.main()
