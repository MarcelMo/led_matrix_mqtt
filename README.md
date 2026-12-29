# LED-Matrix per MQTT

Jede LED von `led01` bis `led64` hat eigene Einstellungen. Mit diesen Nachrichten pulsiert LED 1 einmal alle zwei Sekunden in der eingestellten Farbe.

| Topic | Payload |
| --- | --- |
| `mqtt.0.ledmatrix.led01.freq` | `0.5` |
| `mqtt.0.ledmatrix.led01.pulse` | `true` |
| `mqtt.0.ledmatrix.led01.blink` | `true` |
| `mqtt.0.ledmatrix.led01.state` | `true` |

Bei aktivem Blinken wechselt die Helligkeit mit `.pulse=true` weich zwischen 15 und 100 Prozent. Mit `.pulse=false` blinkt die LED wie bisher an und aus. Das ist die Voreinstellung.

Mit `.blink=false` leuchtet die eingeschaltete LED dauerhaft. Mit `.state=false` geht sie aus. Die Auswahl für `.pulse` bleibt in beiden Fällen gespeichert.
