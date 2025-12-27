#define STB_IMAGE_IMPLEMENTATION
#include "./include/stb_image.h"
#include <math.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

#ifdef _WIN32
#include <io.h>
#include <windows.h>
#else
#include <sys/ioctl.h>
#endif

#include <unistd.h>

typedef struct {
  char *file_path;
  size_t max_width;
  size_t max_height;
  double character_ratio;
  double edge_threshold;
  int use_retro_colors;
} args_t;

typedef struct {
  size_t width;
  size_t height;
  size_t channels;
  double *data;
} image_t;

typedef struct {
  double hue;
  double saturation;
  double value;
} hsv_t;

#define DEFAULT_MAX_WIDTH 64
#define DEFAULT_MAX_HEIGHT 48
#define DEFAULT_CHARACTER_RATIO 2.0
#define DEFAULT_EDGE_THRESHOLD 4.0
#define RESET "\x1b[0m"
#define VALUE_CHARS " .-=+*x#$&X@"
#define N_VALUES (sizeof(VALUE_CHARS) - 1)

args_t parse_args(int argc, char *argv[]);

image_t load_image(const char *file_path);
void free_image(image_t *image);

image_t make_resized(image_t *original, size_t max_width, size_t max_height,
                     double character_ratio);

image_t make_grayscale(image_t *original);

double *get_pixel(image_t *image, size_t x, size_t y);
void set_pixe(image_t *image, size_t x, size_t y, const double *new_pixel);

void get_average(image_t *image, double *average, size_t x1, size_t x2,
                 size_t y1, size_t y2);

void get_convolution(image_t *image, double *kernel, double *out);
void get_sobel(image_t *image, double *out_x, double *out_y);

void print_image(image_t *image, double edge_threshold, int use_retro_colors);

void print_help(char *exec_alias);
int get_terminal_size(size_t *width, size_t *height);

double *get_max(double *a, double *b, double *c);
double *get_min(double *a, double *b, double *c);

hsv_t rgb_to_hsv(double red, double green, double blue);
void hsv_to_rgb(const hsv_t *hsv, double *r, double *g, double *b);
void get_retro_rgb(const hsv_t *hsv, int *out_r, int *out_g, int *out_b);
double calculate_grayscale_from_hsv(const hsv_t *hsv);
char get_ascii_char(double grayscale);
char get_sobel_angle_char(double sobel_angle);

int main(const int argc, char *argv[]) {
  const args_t args = parse_args(argc, argv);

  if (args.file_path == NULL) {
    return 1;
  }

  image_t original = load_image(args.file_path);
  if (!original.data)
    return 1;

  image_t resized = make_resized(&original, args.max_width, args.max_height,
                                 args.character_ratio);
  if (!resized.data) {
    free(original.data);
    return 1;
  }

  print_image(&resized, args.edge_threshold, args.use_retro_colors);

  free(original.data);
  free(resized.data);

  return 0;
}

void print_help(char *exec_alias) {
  printf("USAGE:\n");
  printf("\t%s <path/to/image> [OPTIONS]\n\n", exec_alias);

  printf("ARGUMENTS:\n");
  printf("\t<path/to/image>\t\tPath to image file\n\n");

  printf("OPTIONS:\n");
  printf("\t-mw <width>\t\tMaximum width in characters (default: terminal "
         "width OR %d)\n",
         DEFAULT_MAX_WIDTH);
  printf("\t-mh <height>\t\tMaximum height in characters (default: terminal "
         "height OR %d)\n",
         DEFAULT_MAX_HEIGHT);
  printf("\t-et <threshold>\t\tEdge detection threshold, range: 0.0 - 4.0 "
         "(default: %.1f, disabled)\n",
         DEFAULT_EDGE_THRESHOLD);
  printf(
      "\t-cr <ratio>\t\tHeight-to-width ratio for characters (default: %.1f)\n",
      DEFAULT_CHARACTER_RATIO);
  printf("\t--retro-colors\t\tUse 3-bit retro color palette (8 colors) instead "
         "of 24-bit truecolor\n");
}

args_t parse_args(int argc, char *argv[]) {
  args_t args = {.file_path = NULL,
                 .max_width = DEFAULT_MAX_WIDTH,
                 .max_height = DEFAULT_MAX_HEIGHT,
                 .character_ratio = DEFAULT_CHARACTER_RATIO,
                 .edge_threshold = DEFAULT_EDGE_THRESHOLD,
                 .use_retro_colors = 0};

  get_terminal_size(&args.max_width, &args.max_height);

  if (argc == 1) {
    print_help(argv[0]);
    return args;
  }

  if (!strcmp(argv[1], "-h")) {
    print_help(argv[0]);
    return args;
  } else {
    args.file_path = argv[1];
  }

  for (size_t i = 2; i < (size_t)argc; i++) {
    if (!strcmp(argv[i], "-mw") && i + 1 < (size_t)argc)
      args.max_width = (size_t)atoi(argv[++i]);
    else if (!strcmp(argv[i], "-mh") && i + 1 < (size_t)argc)
      args.max_height = (size_t)atoi(argv[++i]);
    else if (!strcmp(argv[i], "-et") && i + 1 < (size_t)argc)
      args.edge_threshold = atof(argv[++i]);
    else if (!strcmp(argv[i], "-cr") && i + 1 < (size_t)argc)
      args.character_ratio = atof(argv[++i]);
    else if (!strcmp(argv[i], "--retro-colors"))
      args.use_retro_colors = 1;
    else
      fprintf(stderr, "Warning: Ignoring invalid or incomplete argument '%s'\n",
              argv[i]);
  }

  return args;
}

int get_terminal_size(size_t *width, size_t *height) {
#ifdef _WIN32
  if (!_isatty(0))
    return 0;
  HANDLE hConsole = GetStdHandle(STD_OUTPUT_HANDLE);
  if (hConsole == INVALID_HANDLE_VALUE)
    return 0;

  CONSOLE_SCREEN_BUFFER_INFO csbi;
  if (!GetConsoleScreenBufferInfo(hConsole, &csbi))
    return 0;

  *width = csbi.srWindow.Right - csbi.srWindow.Left + 1;
  *height = csbi.srWindow.Bottom - csbi.srWindow.Top + 1;
#else
  if (!isatty(0))
    return 0;

  struct winsize ws;

  if (ioctl(0, TIOCGWINSZ, &ws) == 0) {
    *width = (size_t)ws.ws_col;
    *height = (size_t)ws.ws_row;
    return 1;
  }
#endif
  return 0;
}

image_t load_image(const char *file_path) {
  int width, height, channels;
  unsigned char *raw_data = stbi_load(file_path, &width, &height, &channels, 0);

  if (!raw_data) {
    fprintf(stderr, "Error: Failed to load image '%s': %s!\n", file_path,
            stbi_failure_reason());
    return (image_t){0};
  }

  size_t total_size = height * width * channels;
  double *data = calloc(total_size, sizeof(*data));

  if (!data) {
    fprintf(stderr, "Error: Failed to allocate memory for image data!\n");
    stbi_image_free(raw_data);
    return (image_t){0};
  }

  for (size_t i = 0; i < total_size; i++) {
    data[i] = raw_data[i] / 255.0;
  }

  stbi_image_free(raw_data);

  return (image_t){.width = (size_t)width,
                   .height = (size_t)height,
                   .channels = (size_t)channels,
                   .data = data};
}

void free_image(image_t *image) {
  if (image && image->data) {
    free(image->data);
    image->data = NULL;
    image->width = image->height = image->channels = 0;
  }
}

double *get_pixel(image_t *image, size_t x, size_t y) {
  return &image->data[(y * image->width + x) * image->channels];
}

void set_pixel(image_t *image, size_t x, size_t y, const double *new_pixel) {
  double *pixel = get_pixel(image, x, y);
  for (size_t c = 0; c < image->channels; c++) {
    pixel[c] = new_pixel[c];
  }
}

void get_average(image_t *image, double *average, size_t x1, size_t x2,
                 size_t y1, size_t y2) {
  for (size_t c = 0; c < image->channels; c++) {
    average[c] = 0.0;
  }

  for (size_t y = y1; y < y2; y++) {
    for (size_t x = x1; x < x2; x++) {
      double *pixel = get_pixel(image, x, y);
      for (size_t c = 0; c < image->channels; c++) {
        average[c] += pixel[c];
      }
    }
  }

  double n_pixel = (double)(x2 - x1) * (y2 - y1);
  for (size_t c = 0; c < image->channels; c++) {
    average[c] /= n_pixel;
  }
}

image_t make_resized(image_t *original, size_t max_width, size_t max_height,
                     double character_ratio) {
  size_t width, height;
  size_t channels = original->channels;

  size_t proposed_height =
      (original->height * max_width) / (character_ratio * original->width);

  if (proposed_height <= max_height) {
    width = max_width, height = proposed_height;
  } else {
    width =
        (character_ratio * original->width * max_height) / (original->height);
    height = max_height;
  }

  double *data = calloc(width * height * channels, sizeof(*data));
  if (!data) {
    fprintf(stderr, "Error: Failed to allocate memory for resized image!\n");
    return (image_t){0};
  }

  for (size_t j = 0; j < height; j++) {
    size_t y1 = (j * original->height) / (height);
    size_t y2 = ((j + 1) * original->height) / (height);
    for (size_t i = 0; i < width; i++) {
      size_t x1 = (i * original->width) / (width);
      size_t x2 = ((i + 1) * original->width) / (width);

      get_average(original, &data[(i + j * width) * channels], x1, x2, y1, y2);
    }
  }

  return (image_t){
      .width = width, .height = height, .channels = channels, .data = data};
}

image_t make_grayscale(image_t *original) {
  size_t width = original->width;
  size_t height = original->height;
  size_t channels = 1;

  double *data = calloc(width * height, sizeof(*data));
  if (!data) {
    fprintf(stderr, "Error: Failed to allocate memory for resized image!\n");
    return (image_t){0};
  }

  image_t new = {
      .width = width, .height = height, .channels = channels, .data = data};

  for (size_t y = 0; y < height; y++) {
    for (size_t x = 0; x < width; x++) {
      double *pixel = get_pixel(original, x, y);

      double grayscale =
          0.2126 * pixel[0] + 0.7152 * pixel[1] + 0.0722 * pixel[2];

      set_pixel(&new, x, y, &grayscale);
    }
  }

  return new;
}

double calculate_convolution_value(image_t *image, double *kernel, size_t x,
                                   size_t y, size_t c) {
  double result = 0.0;

  for (int j = -1; j < 2; j++) {
    for (int i = -1; i < 2; i++) {
      size_t image_index =
          c + ((x + i) + (y + j) * image->width) * image->channels;
      size_t kernel_index = (i + 1) + (j + 1) * 3;

      result += kernel[kernel_index] * image->data[image_index];
    }
  }

  return result;
}

void get_convolution(image_t *image, double *kernel, double *out) {
  for (size_t y = 1; y < image->height - 1; y++) {
    for (size_t x = 1; x < image->width - 1; x++) {
      for (size_t c = 0; c < image->channels; c++) {
        size_t image_index = c + (x + y * image->width) * image->channels;
        out[image_index] = calculate_convolution_value(image, kernel, x, y, c);
      }
    }
  }
}

void get_sobel(image_t *image, double *out_x, double *out_y) {
  double Gx[] = {-1., 0., 1., -2., 0., 2., -1., 0., 1};
  double Gy[] = {1., 2., 1., 0., 0., 0., -1., -2., -1};

  get_convolution(image, Gx, out_x);
  get_convolution(image, Gy, out_y);
}

double *get_max(double *a, double *b, double *c) {
  if ((*a >= *b) && (*a >= *c)) {
    return a;
  } else if (*b >= *c) {
    return b;
  } else {
    return c;
  }
}

double *get_min(double *a, double *b, double *c) {
  if ((*a <= *b) && (*a <= *c)) {
    return a;
  } else if (*b <= *c) {
    return b;
  } else {
    return c;
  }
}

hsv_t rgb_to_hsv(double red, double green, double blue) {
  hsv_t hsv;

  double *max = get_max(&red, &green, &blue);
  double *min = get_min(&red, &green, &blue);

  hsv.value = *max;
  double chrome = hsv.value - *min;

  if (fabs(hsv.value) < 1e-4) {
    hsv.saturation = 0.0;
  } else {
    hsv.saturation = chrome / hsv.value;
  }

  if (chrome < 1e-4) {
    hsv.hue = 0.0;
  } else if (max == &red) {
    hsv.hue = 60.0 * fmod((green - blue) / chrome, 6.0);
    if (hsv.hue < 0.0)
      hsv.hue += 360.0;
  } else if (max == &green) {
    hsv.hue = 60.0 * (2.0 + (blue - red) / chrome);
  } else {
    hsv.hue = 60.0 * (4.0 + (red - green) / chrome);
  }

  return hsv;
}

void hsv_to_rgb(const hsv_t *hsv, double *r, double *g, double *b) {
  double c = hsv->value * hsv->saturation;
  double h_prime = hsv->hue / 60.0;

  double x = c * (1.0 - fabs(fmod(h_prime, 2.0) - 1.0));

  double r1, g1, b1;

  if (h_prime >= 0.0 && h_prime < 1.0) {
    r1 = c;
    g1 = x;
    b1 = 0.0;
  } else if (h_prime >= 1.0 && h_prime < 2.0) {
    r1 = x;
    g1 = c;
    b1 = 0.0;
  } else if (h_prime >= 2.0 && h_prime < 3.0) {
    r1 = 0.0;
    g1 = c;
    b1 = x;
  } else if (h_prime >= 3.0 && h_prime < 4.0) {
    r1 = 0.0;
    g1 = x;
    b1 = c;
  } else if (h_prime >= 4.0 && h_prime < 5.0) {
    r1 = x;
    g1 = 0.0;
    b1 = c;
  } else {
    r1 = c;
    g1 = 0.0;
    b1 = x;
  }

  double m = hsv->value - c;
  *r = r1 + m;
  *g = g1 + m;
  *b = b1 + m;
}

void get_retro_rgb(const hsv_t *hsv, int *out_r, int *out_g, int *out_b) {
  hsv_t quantized_hsv = *hsv;
  quantized_hsv.value = 0.0;

  quantized_hsv.hue = round(quantized_hsv.hue / 60.0) * 60.0;
  if (quantized_hsv.hue >= 360.0)
    quantized_hsv.hue = 0.0;

  quantized_hsv.saturation = (quantized_hsv.saturation < 0.25) ? 0.0 : 1.0;
  double r, g, b;
  hsv_to_rgb(&quantized_hsv, &r, &g, &b);

  *out_r = (int)(r * 255);
  *out_g = (int)(g * 255);
  *out_b = (int)(b * 255);
}

double calculate_grayscale_from_hsv(const hsv_t *hsv) {
  return hsv->value * hsv->value;
}

char get_ascii_char(double grayscale) {
  size_t index = (size_t)(grayscale * N_VALUES);

  if (index >= N_VALUES) {
    index = N_VALUES - 1;
  }

  return VALUE_CHARS[index];
}

char get_sobel_angle_char(double sobel_angle) {
  if ((22.5 <= sobel_angle && sobel_angle <= 67.5) ||
      (-157.5 <= sobel_angle && sobel_angle <= -112.5))
    return '\\';
  else if ((67.5 <= sobel_angle && sobel_angle <= 112.5) ||
           (-112.5 <= sobel_angle && sobel_angle <= -67.5))
    return '_';
  else if ((112.5 <= sobel_angle && sobel_angle <= 157.5) ||
           (-67.5 <= sobel_angle && sobel_angle <= -22.5))
    return '/';
  else
    return '|';
}

void print_image(image_t *image, double edge_threshold, int use_retro_colors) {
  image_t grayscale = make_grayscale(image);
  double *sobel_x =
      calloc(grayscale.width * grayscale.height, sizeof(*sobel_x));
  double *sobel_y =
      calloc(grayscale.width * grayscale.height, sizeof(*sobel_y));

  if (!sobel_x || !sobel_y)
    fprintf(stderr, "Error: Failed to allocate memory for edge detection!\n");
  if (edge_threshold < 4.0)
    get_sobel(&grayscale, sobel_x, sobel_y);

  for (size_t y = 0; y < image->height; y++) {
    for (size_t x = 0; x < image->width; x++) {
      double *pixel = get_pixel(image, x, y);

      size_t index = y * image->width + x;

      double sx = sobel_x[index];
      double sy = sobel_y[index];

      double square_sobel_magnitude = sx * sx + sy * sy;
      double sobel_angle = atan2(sy, sx) * 180.0 / M_PI;

      char ascii_char;

      double grayscale;
      int r = 255, g = 255, b = 255;

      if (image->channels <= 2) {
        grayscale = pixel[0];
        r = g = b = (int)(pixel[0] * 255);
      } else {
        hsv_t hsv = rgb_to_hsv(pixel[0], pixel[1], pixel[2]);
        grayscale = calculate_grayscale_from_hsv(&hsv);

        hsv.value = 1.0;

        if (use_retro_colors) {
          get_retro_rgb(&hsv, &r, &g, &b);
        } else {
          double r_d, g_d, b_d;
          hsv_to_rgb(&hsv, &r_d, &g_d, &b_d);
          r = (int)(r_d * 255);
          g = (int)(g_d * 255);
          b = (int)(b_d * 255);
        }
      }
      ascii_char = get_ascii_char(grayscale);

      if (square_sobel_magnitude >= edge_threshold * edge_threshold)
        ascii_char = get_sobel_angle_char(sobel_angle);

      printf("\x1b[38;2;%d;%d;%dm%c", r, g, b, ascii_char);
    }
    printf("\n");
  }
  printf("%s", RESET);

  free(sobel_x);
  free(sobel_y);
  free_image(&grayscale);
}
