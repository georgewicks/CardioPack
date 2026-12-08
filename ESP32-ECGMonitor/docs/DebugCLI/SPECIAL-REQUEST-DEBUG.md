
Hi Euler,

Here's some background: the way I did the PCB protoboard design was to specify a few common rails to be used for the 3.3v, GND, SDA, and SCL, since there are several device boards that all need 3.3v, GND, SDA, and SCL signals in order to function. These "rails" are long metal traces that will carry the same signal throughout the length of the board, which makes them convenient for distributing a standard signal such as voltage, as well as the SDA/SC: backbone for I2C transactions. The long rails make for an easy signal distribution method.

For a given breakout board which is used as an I2C addressable device, a connection from the PCB protoboard 3.3v "rail" to a pin on the device breakout will give the device 3.3v, likewise, for the GND "rail", the SDA "rail", and the SCL "rail". That way, we have a distribution system for providing power and data transfer to various device breakout boards that we want to attach to the PCB protoboard.

Hence, there is a localized 3.3v, GND, SDA, and SCL connection for each device on the PCB protoboard, from the main 3.3v, GND, SDA, and SCL "rails".

Since I have seen the OLED screen get filled with correct graphical data on the screen, it would appear that the power and I2C "rails" are just find, it looks like the SDA/SCL in general works, however, problems emerge on the individual device board's connections to the power and I2C rails. I hope this explains what I believe is going on here, in particular with the ADS1115 board. 

I brought this up before that I discovered sloppy soldering and desoldering some connections on the protoboard has caused some of the eyelets on the traces are worn down, and may not conduct the signal with 100% integrity, hence the device board may be malfunctioning.

SO, for example, I want to be able to compare what the common SDA rail has against what the SDA connection line on the ADS1115 device has, from an oscope dual trace says. Likewise, we might want to do the same for the SCL rail.

For your reference, I have included an image of the back of the PCB protoboard, populated with the various device breakout boards soldered to the back of the protoboard. I have labeled the SCL, GND, SDA, and 3.3v rails - text is in white.  The image is at images/PCB-protoboard-troubleshooting/solderingpcbprotoboard/current-pcb-protoboard.jpeg.

I am hoping that this will explain a bit better what I want to do for troubleshooting this problem, but please do let me know if you have any questions that need further clarification.

A also need to know if you can see to it that there are similar testing functions for the RTC and OLED boards, since they also rely on connections to the 3.3v, GND, SDA, and SCL rails. It looks like the OLED does work on occasion, although there is something that has to be shaken out for that as well.

Thanks,
George

