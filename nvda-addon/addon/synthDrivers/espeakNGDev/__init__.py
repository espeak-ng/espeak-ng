# A part of NonVisual Desktop Access (NVDA)
# Copyright (C) 2007-2026 NV Access Limited, Peter Vágner, Aleksey Sadovoy, Leonard de Ruijter
# This file is covered by the GNU General Public License.
# Adapted from NVDA 2026.3.2 for eSpeak NG Development.
# https://github.com/nvaccess/nvda/blob/release-2026.3.2/copying.txt

import os
from collections import OrderedDict

import addonHandler
from autoSettingsUtils.driverSetting import DriverSetting
from autoSettingsUtils.utils import StringParameterInfo
from languageHandler import (
	getLanguage,
	stripLocaleFromLangCode,
)
from logHandler import log
from speech.commands import (
	BreakCommand,
	CharacterModeCommand,
	IndexCommand,
	LangChangeCommand,
	PhonemeCommand,
	PitchCommand,
	RateCommand,
	VolumeCommand,
)
from speech.types import SpeechSequence
from speechXml import toXmlLang
from synthDriverHandler import SynthDriver, VoiceInfo, synthDoneSpeaking, synthIndexReached

from . import _espeak

addonHandler.initTranslation()


class SynthDriver(SynthDriver):
	name = "espeakNGDev"
	description = "eSpeak NG Development"

	supportedSettings = (
		SynthDriver.VoiceSetting(),
		SynthDriver.VariantSetting(),
		SynthDriver.RateSetting(),
		SynthDriver.RateBoostSetting(),
		DriverSetting(
			"acceleration",
			# Translators: How eSpeak speeds up speech at high rates.
			_("Fast speech method"),
			availableInSettingsRing=True,
			defaultVal="sonic",
		),
		SynthDriver.PitchSetting(),
		SynthDriver.InflectionSetting(),
		SynthDriver.VolumeSetting(),
	)
	supportedCommands = {  # noqa: RUF012
		IndexCommand,
		CharacterModeCommand,
		LangChangeCommand,
		BreakCommand,
		PitchCommand,
		RateCommand,
		VolumeCommand,
		PhonemeCommand,
	}
	supportedNotifications = {synthIndexReached, synthDoneSpeaking}  # noqa: RUF012

	# A mapping of commonly used language codes to eSpeak languages.
	# Introduced due to eSpeak issue: https://github.com/espeak-ng/espeak-ng/issues/1200
	# These are used when eSpeak doesn't support a given language code
	# but a default alias is appropriate.
	_defaultLangToLocale = {  # noqa: RUF012
		# Languages without locale that aren't supported in eSpeak 7e5457f91e10,
		# with a language with locale that is supported.
		# Found via:
		# set(stripLocaleFromLangCode(lang) for lang in self.availableLanguages).difference(self.availableLanguages)
		"en": "en-gb",
		"chr": "chr-US-Qaaa-x-west",
		"fr": "fr-fr",
	}

	availableLanguages: set[str | None]
	"""Set of available languages in eSpeak NG."""

	@classmethod
	def check(cls):
		return _espeak.isAvailable()

	def __init__(self):
		version = addonHandler.getCodeAddon().manifest["version"]
		_espeak.initialize(self._onIndexReached)
		try:
			log.info("eSpeak NG Development %s, engine %s", version, _espeak.info())
			lang = getLanguage()
			_espeak.setVoiceByLanguage(lang)
			self._language = lang
			self._variantDict = _espeak.getVariantDict()
			self.variant = "max"
			self.rate = 30
			self.pitch = 40
			self.inflection = 75
		except Exception:
			_espeak.terminate()
			raise

	def _get_language(self):
		return self._language

	PROSODY_ATTRS = {  # noqa: RUF012
		PitchCommand: "pitch",
		VolumeCommand: "volume",
		RateCommand: "rate",
	}

	IPA_TO_ESPEAK = {  # noqa: RUF012
		"θ": "T",
		"s": "s",
		"ˈ": "'",
	}

	def _processText(self, text):
		# We need to make several replacements.
		return text.translate(
			{
				0x1: None,  # used for embedded commands
				0x3C: "&lt;",  # <: because of XML
				0x3E: "&gt;",  # >: because of XML
				0x5B: " [",  # [: [[ indicates phonemes
			},
		)

	def _normalizeLangCommand(self, command: LangChangeCommand) -> LangChangeCommand:
		"""
		Checks if a LangChangeCommand language is compatible with eSpeak.
		If not, find a default mapping occurs in L{_defaultLangToLocale}.
		Otherwise, finds a language of a different dialect exists (e.g. ru-ru to ru).
		Returns an eSpeak compatible LangChangeCommand.
		"""
		lowerCaseAvailableLangs = set(lang.lower() for lang in self.availableLanguages)  # noqa: C401
		# Use default language if no command.lang is supplied
		langWithLocale = command.lang if command.lang else self._language
		langWithLocale = toXmlLang(langWithLocale.lower())

		langWithoutLocale: str | None = stripLocaleFromLangCode(langWithLocale)

		# Check for any language where the language code matches, regardless of dialect: e.g. ru-ru to ru
		matchingLangs = filter(
			lambda lang: stripLocaleFromLangCode(lang) == langWithoutLocale,
			lowerCaseAvailableLangs,
		)
		anyLocaleMatchingLang = next(matchingLangs, None)

		# Check from a list of known default mapping locales: e.g. en to en-gb
		# Created due to eSpeak issue: https://github.com/espeak-ng/espeak-ng/issues/1200
		knownDefaultLang = self._defaultLangToLocale.get(langWithoutLocale, None)
		if knownDefaultLang is not None and knownDefaultLang not in self.availableLanguages:
			# This means eSpeak has changed and we need to update the mapping
			log.error(
				f"Default mapping unknown to eSpeak {knownDefaultLang} not in {self.availableLanguages}",
			)
			knownDefaultLang = None

		if langWithLocale in lowerCaseAvailableLangs:
			eSpeakLang = langWithLocale
		elif knownDefaultLang is not None:
			eSpeakLang = knownDefaultLang
		elif langWithoutLocale in lowerCaseAvailableLangs:
			eSpeakLang = langWithoutLocale
		elif anyLocaleMatchingLang is not None:
			eSpeakLang = anyLocaleMatchingLang
		else:
			log.debugWarning(f"Unable to find an eSpeak language for '{langWithLocale}'")
			eSpeakLang = None
		return LangChangeCommand(eSpeakLang)

	def _handleLangChangeCommand(
		self,
		langChangeCommand: LangChangeCommand,
		langChanged: bool,
	) -> str:
		"""Get language xml tags needed to handle a lang change command.
		- if a language change has already been handled for this speech,
		close the open voice tag.
		- if the language is supported by eSpeak, switch to that language.
		- otherwise, switch to the default synthesizer language.
		"""
		langChangeCommand = self._normalizeLangCommand(langChangeCommand)
		voiceChangeXML = ""
		if langChanged:
			# Close existing voice tag
			voiceChangeXML += "</voice>"
		if langChangeCommand.lang is not None:
			# Open new voice tag using eSpeak compatible language
			voiceChangeXML += f'<voice xml:lang="{langChangeCommand.lang}">'
		else:
			# Open new voice tag using default voice
			voiceChangeXML += "<voice>"
		return voiceChangeXML

	# C901 'speak' is too complex
	# Note: when working on speak, look for opportunities to simplify
	# and move logic out into smaller helper functions.
	def speak(self, speechSequence: SpeechSequence):
		textList: list[str] = []
		langChanged = False
		prosody: dict[str, int] = {}
		# We output malformed XML, as we might close an outer tag after opening an inner one; e.g.
		# <voice><prosody></voice></prosody>.
		# However, eSpeak doesn't seem to mind.
		for item in speechSequence:
			if isinstance(item, str):
				textList.append(self._processText(item))
			elif isinstance(item, IndexCommand):
				textList.append('<mark name="%d" />' % item.index)  # noqa: UP031
			elif isinstance(item, CharacterModeCommand):
				textList.append('<say-as interpret-as="characters">' if item.state else "</say-as>")
			elif isinstance(item, LangChangeCommand):
				langChangeXML = self._handleLangChangeCommand(item, langChanged)
				textList.append(langChangeXML)
				langChanged = True
			elif isinstance(item, BreakCommand):
				textList.append(f'<break time="{item.time}ms" />')
			elif type(item) in self.PROSODY_ATTRS:
				if prosody:
					# Close previous prosody tag.
					textList.append("</prosody>")
				attr = self.PROSODY_ATTRS[type(item)]
				if item.multiplier == 1:
					# Returning to normal.
					try:
						del prosody[attr]
					except KeyError:
						pass
				else:
					prosody[attr] = int(item.multiplier * 100)
				if not prosody:
					continue
				textList.append("<prosody")
				for attr, val in prosody.items():
					textList.append(' %s="%d%%"' % (attr, val))  # noqa: UP031
				textList.append(">")
			elif isinstance(item, PhonemeCommand):
				# We can't use str.translate because we want to reject unknown characters.
				try:
					phonemes = "".join([self.IPA_TO_ESPEAK[char] for char in item.ipa])
					# There needs to be a space after the phoneme command.
					# Otherwise, eSpeak will announce a subsequent SSML tag instead of processing it.
					textList.append("[[%s]] " % phonemes)  # noqa: UP031
				except KeyError:
					log.debugWarning("Unknown character in IPA string: %s" % item.ipa)  # noqa: UP031
					if item.text:
						textList.append(self._processText(item.text))
			else:
				log.error("Unknown speech: %s" % item)  # noqa: UP031
		# Close any open tags.
		if langChanged:
			textList.append("</voice>")
		if prosody:
			textList.append("</prosody>")
		text = "".join(textList)
		_espeak.speak(text)
		# If self.rate is not the same as self._rate, that means
		# the rate has been changed without calling _set_rate
		# (this can happen due to a bug in eSpeak's handling of SSML).
		if self.rate != self._rate:
			self.rate = self._rate

	def cancel(self):
		_espeak.stop()

	def pause(self, switch):
		_espeak.pause(switch)

	availableAccelerations = {
		"sonic": StringParameterInfo("sonic", "Sonic"),
		# Translators: Use eSpeak's own timing instead of Sonic time compression.
		"native": StringParameterInfo("native", _("Native")),
	}
	_acceleration = "sonic"

	def _get_acceleration(self):
		# Report the selection immediately even when the change is queued.
		return self._acceleration

	def _set_acceleration(self, method):
		if method not in self.availableAccelerations:
			method = "sonic"
		_espeak.setParameter(_espeak.espeakUSE_SONIC, int(method == "sonic"), 0)
		self._acceleration = method

	_rateBoost = False
	_rate: int
	RATE_BOOST_MULTIPLIER = 3

	def _get_rateBoost(self):
		return self._rateBoost

	def _set_rateBoost(self, enable):
		if enable == self._rateBoost:
			return
		rate = self.rate
		self._rateBoost = enable
		self.rate = rate

	def _get_rate(self):
		val = _espeak.getParameter(_espeak.espeakRATE, 1)
		if self._rateBoost:
			val = int(val / self.RATE_BOOST_MULTIPLIER)
		return self._paramToPercent(val, _espeak.minRate, _espeak.maxRate)

	def _set_rate(self, rate):
		self._rate = rate
		val = self._percentToParam(rate, _espeak.minRate, _espeak.maxRate)
		if self._rateBoost:
			val = int(val * self.RATE_BOOST_MULTIPLIER)
		_espeak.setParameter(_espeak.espeakRATE, val, 0)

	def _get_pitch(self):
		val = _espeak.getParameter(_espeak.espeakPITCH, 1)
		return self._paramToPercent(val, _espeak.minPitch, _espeak.maxPitch)

	def _set_pitch(self, pitch):
		val = self._percentToParam(pitch, _espeak.minPitch, _espeak.maxPitch)
		_espeak.setParameter(_espeak.espeakPITCH, val, 0)

	def _get_inflection(self):
		val = _espeak.getParameter(_espeak.espeakRANGE, 1)
		return self._paramToPercent(val, _espeak.minPitch, _espeak.maxPitch)

	def _set_inflection(self, val):
		val = self._percentToParam(val, _espeak.minPitch, _espeak.maxPitch)
		_espeak.setParameter(_espeak.espeakRANGE, val, 0)

	def _get_volume(self) -> int:
		return _espeak.getParameter(_espeak.espeakVOLUME, 1)

	def _set_volume(self, volume: int):
		_espeak.setParameter(_espeak.espeakVOLUME, volume, 0)

	def _getAvailableVoices(self):
		voices = OrderedDict()
		for v in _espeak.getVoiceList():
			language = _espeak.decodeEspeakString(v.languages[1:])
			# #7167: Some languages names contain unicode characters EG: Norwegian Bokmål
			name = _espeak.decodeEspeakString(v.name)
			# #5783: For backwards compatibility, voice identifies should always be lowercase
			identifier = os.path.basename(_espeak.decodeEspeakString(v.identifier)).lower()
			voices[identifier] = VoiceInfo(identifier, name, language)
		return voices

	def _get_voice(self):
		curVoice = getattr(self, "_voice", None)
		if curVoice:
			return curVoice
		curVoice = _espeak.getCurrentVoice()
		if not curVoice:
			return ""
		# #5783: For backwards compatibility, voice identifies should always be lowercase
		return _espeak.decodeEspeakString(curVoice.identifier).split("+")[0].lower()

	def _set_voice(self, identifier):
		if not identifier:
			return
		# #5783: For backwards compatibility, voice identifies should always be lowercase
		identifier = identifier.lower()
		if "\\" in identifier:
			identifier = os.path.basename(identifier)
		self._voice = identifier
		try:
			_espeak.setVoiceAndVariant(voice=identifier, variant=self._variant)
		except Exception:
			self._voice = None
			raise
		self._language = super().language

	def _onIndexReached(self, index):
		if index is not None:
			synthIndexReached.notify(synth=self, index=index)
		else:
			synthDoneSpeaking.notify(synth=self)

	def terminate(self):
		_espeak.terminate()

	def _get_variant(self):
		return self._variant

	def _set_variant(self, val):
		self._variant = val if val in self._variantDict else "max"
		_espeak.setVoiceAndVariant(variant=self._variant)

	def _getAvailableVariants(self):
		return OrderedDict((ID, VoiceInfo(ID, name)) for ID, name in self._variantDict.items())
