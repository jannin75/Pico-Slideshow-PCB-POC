//Core libraries
#include <SPI.h>                  //Core SPI library
#include <Adafruit_GFX.h>         //Adafruit GFX graphics library
#include <Adafruit_ILI9341.h>     //ILI9341 adafruit Hardware-specific library for slideshow
#include <SD.h>                   //SD card/filesystem library
#include <TFT_eSPI.h>             //TFT_eSPI graphics library for clock sprites
#include <RTClib.h>               //RTC Library
#include <Wire.h>                 //i2c support for RTC/touch module
#include <Adafruit_FT6206.h>      //Adafruit Cap Touch Library

// ili9341 pins for adafruit gfx
#define TFT1_CS 17	//PICO SPI0 CSn
#define TFT1_MISO 16	//PICO SPI0 RX
#define TFT1_MOSI 19	//PICO SPI0 TX
#define TFT1_CLK 18	//PICO SPI0 SCK
#define TFT1_RST 21	//PICO GP1
#define TFT1_DC 20	//PICO GP0
#define SD_CS 11  //GPIO 22 

//cap touch pins - using same i2c as rtc
#define CTP_INT 14
#define CTP_SDA 12
#define CTP_RST //to 3.3v
#define CTP_SCL 13

//ili9341 display setup using adafruit gfx
Adafruit_ILI9341 tft = Adafruit_ILI9341(TFT1_CS, TFT1_DC, TFT1_RST);

//Cap touch on ili9341 setup
Adafruit_FT6206 touch = Adafruit_FT6206();

//Slideshow stuff
char *Files[1000];
int Filecounter = 0;
int slideshowinterval = 60000;   //ms between images in slideshow
#define BUFFPIXEL 20

// These read 16- and 32-bit types from the SD card file.
// BMP data is stored little-endian, Arduino is little-endian too.
// May need to reverse subscript order if porting elsewhere.
uint16_t read16(File f) {
  uint16_t result;
  ((uint8_t *)&result)[0] = f.read(); // LSB
  ((uint8_t *)&result)[1] = f.read(); // MSB
  return result;
}

uint32_t read32(File f) {
  uint32_t result;
  ((uint8_t *)&result)[0] = f.read(); // LSB
  ((uint8_t *)&result)[1] = f.read();
  ((uint8_t *)&result)[2] = f.read();
  ((uint8_t *)&result)[3] = f.read(); // MSB
  return result;
}


//clock related definitions
int sDeg,mDeg,hDeg;
unsigned long ms = millis();
unsigned long mms = millis();
byte start = 1;         // initial start flag
byte display_sHand = 1; // display seconds hand 0=no, 1=yes
bool initial = 1;
char buffer[20];
char d[32];
char t[32];

#define SIXTIETH 0.016666667
#define TWELFTH 0.08333333
#define SIXTIETH_RADIAN 0.10471976
#define TWELFTH_RADIAN 0.52359878
#define RIGHT_ANGLE_RADIAN 1.5707963
#define DEG2RAD 0.0174532925

//colors
#define buttonColor ILI9341_BLUE
#define MARK_COLOR 0x0000    //Clock Marks
#define SUBMARK_COLOR 0xF800 //Clock Marks

int mcounter = 0;

// global x y for cap touch
int BtnX, BtnY;

// other menu related items
int scounter = 0;
bool inRange(int val, int minimum, int maximum) {
  return ((minimum <= val) && (val <= maximum));
}

void setup() {
  //Slideshow/Touch related setup
  //Start serial interface
  Serial.begin(115200);
  delay(500);
  Serial.println("Section setup() - Section Begin");

  //init RTC
  Wire.setSDA (CTP_SDA);
  Wire.setSCL (CTP_SCL);
  
  //init ili9341 adafruit gfx display
  tft.begin();           //Initialize screen
  tft.invertDisplay(1);  //invert colors for ili9341
  tft.setRotation(1);    //set ili9341 landscape
  tft.fillScreen(ILI9341_BLACK);    //fill screen with black
  tft.setTextColor(ILI9341_WHITE);  //set text color to white
  tft.setCursor( 10, 20 );          //set place to start printing text
  tft.print("ILI9341 tft screen init succeeded.");   //print status message on ili9341 display
  Serial.println(F("Section setup() - ILI9341 tft screen init succeeded."));  //print status to serial
  delay(1000);    //wait 1 second to display status

    //init sd card
  Serial.println(F("Section setup() - Initializing filesystem..."));
  if(!SD.begin(SD_CS, SD_SCK_MHZ(20))) {
    Serial.println(F("Section setup() - SD begin() failed"));
    tft.setCursor( 10, 30 );
    tft.print("SD card init failed");   //display test message to ili9341 display
    delay(1000);  //wait one minute to display error
    for(;;); // Fatal error, do not continue
  }
  File root = SD.open("/");  // open SD card main root
  //delay(100);
  //printDirectory(root, 0);   //print directory to serial
  tft.setCursor(10, 30);
  tft.print("SD card init succeeded");   //display test message to ili9341 display
  Serial.println("Section setup() - SD init succeeded!");
  delay(1000);    //wait 1 second to display status  

  //init touch
  //Wire.setSDA (CTP_SDA);
  //Wire.setSCL (CTP_SCL);
  if (! touch.begin(50, &Wire)) {  // pass in 'sensitivity' coefficient and I2C bus
   Serial.println("Section setup() - FT6X36 init failed");  //debug info
   while (1) delay(10);
  }
  tft.setCursor(10, 40);
  tft.print("Touch Screen init succeeded");   
  Serial.println("Section setup() - FT6X36 Touch Screen init succeeded.");  //debug info
  delay(1000);    //wait 1 second to display status 
  Serial.println("Section setup() - Section End");  //debug info
}

void loop() {
  //Setup Menu
  //Populate time from RTC to clock variables
  Serial.println("Section loop() - Section start");  //debug info

  //Slideshow loop
  Serial.println("Section loop() - Start slideshow");
  File root = SD.open("/");  // open SD card main root
  
  //Display a loop of bmp files from the root fo the SD card
  while (true) {
    tft.fillScreen(ILI9341_BLACK);
    File entry =  root.openNextFile();

    if (! entry) {
      // no more files - begin loop again
      root.close();
      return;
    }
    String filename = String(entry.name());  // get file name
    Serial.println("Next File is:");
    Serial.println(filename);
    uint8_t nameSize = String(entry.name()).length();  // get file name size
    String str1 = String(entry.name()).substring( nameSize - 4 );  // save the last 4 characters (file extension)

    if (str1.equalsIgnoreCase(".bmp")) {  // if the file has '.bmp' extension
      bmpDraw(entry.name(), 0, 0);  //  draw BMP
      entry.close();  // close the file
      unsigned long showTime = millis();
      bool advance = false;
    //Do we advance to the next image? Touch or interval?
      while (!advance) {
        if (touch.touched()) {
          ProcessTouch();
          advance = true;
        }
        if (millis() - showTime >= slideshowinterval) {
        advance = true;
        }
      //delay(slideshowinterval);   // delay and then go on to the next bmp file in loop
      delay(50);
      }

    } else {
      Serial.println("Not .bmp file, skipping");    //if not a bmp file close and move on
      entry.close();
    }
  }
  Serial.println("Section loop() - Section end");
}

void bmpDraw(const char *filename, uint8_t x, uint16_t y) {
  // function to draw the bmp files - could add this to another library to save space here?
  File     bmpFile;
  int      bmpWidth, bmpHeight;   // W+H in pixels
  uint8_t  bmpDepth;              // Bit depth (currently must be 24)
  uint32_t bmpImageoffset;        // Start of image data in file
  uint32_t rowSize;               // Not always = bmpWidth; may have padding
  uint8_t  sdbuffer[3 * BUFFPIXEL]; // pixel buffer (R+G+B per pixel)
  uint8_t  buffidx = sizeof(sdbuffer); // Current position in sdbuffer
  boolean  goodBmp = false;       // Set to true on valid header parse
  boolean  flip    = true;        // BMP is stored bottom-to-top
  int      w, h, row, col;
  uint8_t  r, g, b;
  uint32_t pos = 0, startTime = millis();

  //check image size is within the screen size
  if ((x >= tft.width()) || (y >= tft.height())) return;

  //print status to serial interface
  Serial.println();
  Serial.print(F("Loading image '"));
  Serial.print(filename);
  Serial.println('\'');

  // Open requested file on SD card
  if ((bmpFile = SD.open(filename)) == NULL) {
    Serial.print(F("File not found"));
    return;
  }

  // Parse BMP header
  if (read16(bmpFile) == 0x4D42) { // BMP signature
    Serial.print(F("File size: ")); Serial.println(read32(bmpFile));
    (void)read32(bmpFile); // Read & ignore creator bytes
    bmpImageoffset = read32(bmpFile); // Start of image data
    Serial.print(F("Image Offset: ")); Serial.println(bmpImageoffset, DEC);
    // Read DIB header
    Serial.print(F("Header size: ")); Serial.println(read32(bmpFile));
    bmpWidth  = read32(bmpFile);
    bmpHeight = read32(bmpFile);
    if (read16(bmpFile) == 1) { // # planes -- must be '1'
      bmpDepth = read16(bmpFile); // bits per pixel
      Serial.print(F("Bit Depth: ")); Serial.println(bmpDepth);
      if ((bmpDepth == 24) && (read32(bmpFile) == 0)) { // 0 = uncompressed

        goodBmp = true; // Supported BMP format -- proceed!
        Serial.print(F("Image size: "));
        Serial.print(bmpWidth);
        Serial.print('x');
        Serial.println(bmpHeight);

        // BMP rows are padded (if needed) to 4-byte boundary
        rowSize = (bmpWidth * 3 + 3) & ~3;

        // If bmpHeight is negative, image is in top-down order.
        // This is not canon but has been observed in the wild.
        if (bmpHeight < 0) {
          bmpHeight = -bmpHeight;
          flip      = false;
        }

        // Crop area to be loaded
        w = bmpWidth;
        h = bmpHeight;
        if ((x + w - 1) >= tft.width())  w = tft.width()  - x;
        if ((y + h - 1) >= tft.height()) h = tft.height() - y;

        // Set TFT address window to clipped image bounds
        tft.startWrite();
        tft.setAddrWindow(x, y, w, h);

        for (row = 0; row < h; row++) { // For each scanline...

          // Seek to start of scan line.  It might seem labor-
          // intensive to be doing this on every line, but this
          // method covers a lot of gritty details like cropping
          // and scanline padding.  Also, the seek only takes
          // place if the file position actually needs to change
          // (avoids a lot of cluster math in SD library).
          if (flip) // Bitmap is stored bottom-to-top order (normal BMP)
            pos = bmpImageoffset + (bmpHeight - 1 - row) * rowSize;
          else     // Bitmap is stored top-to-bottom
            pos = bmpImageoffset + row * rowSize;
          if (bmpFile.position() != pos) { // Need seek?
            tft.endWrite();
            bmpFile.seek(pos);
            buffidx = sizeof(sdbuffer); // Force buffer reload
          }

          for (col = 0; col < w; col++) { // For each pixel...
            // Time to read more pixel data?
            if (buffidx >= sizeof(sdbuffer)) { // Indeed
              bmpFile.read(sdbuffer, sizeof(sdbuffer));
              buffidx = 0; // Set index to beginning
              tft.startWrite();
            }

            // Convert pixel from BMP to TFT format, push to display
            b = sdbuffer[buffidx++];
            g = sdbuffer[buffidx++];
            r = sdbuffer[buffidx++];
            tft.pushColor(tft.color565(r, g, b));
          } // end pixel
        } // end scanline
        tft.endWrite();
        Serial.print(F("Loaded in "));
        Serial.print(millis() - startTime);
        Serial.println(" ms");
      } // end goodBmp
    }
  }

  bmpFile.close();
  if (!goodBmp) Serial.println(F("BMP format not recognized."));
}

//Print contents of SD card to serial interface as a test.  Could be moved to another library or omitted altogether?
void printDirectory(File dir, int numTabs) {
  while (true) {

    File entry =  dir.openNextFile();
    if (! entry) {
      // no more files
      break;
    }
    for (uint8_t i = 0; i < numTabs; i++) {
      Serial.print('\t');
    }
    Serial.print(entry.name());
    if (entry.isDirectory()) {
      Serial.println("/");
      printDirectory(entry, numTabs + 1);
    } else {
      // files have sizes, directories do not
      Serial.print("\t\t");
      Serial.println(entry.size(), DEC);
    }
    entry.close();
  }
}

void ProcessTouch() {
  Serial.println("Touch Detected");
  TS_Point p = touch.getPoint();
  
  //Touch Mapping
  //BtnX = map(p.y, 320, 0, 320, 0);
  //BtnY = map(p.x, 0, 240, 240, 15);

  BtnX = p.x;
  BtnY = p.y;

  //Debounce
  delay (250);

  //testing touch
  Serial.print(BtnX);
  Serial.print(",");
  Serial.println(BtnY);
  //tft.fillCircle(BtnX, BtnY, 3, ILI9341_RED);
}