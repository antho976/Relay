// A mesh as numpy writes it, read as the .glb it would have been (npz.c).
#pragma once
#include "file/bytes.h"
#include "solid/net.h"

bool import_is_npz(const void *file, size_t n);
/// An array: `rows` things of `each` numbers, kind and size as numpy tells them ('f', 'i', 'u'; bytes); of three dimensions `deep` of them are a row's row.
typedef struct { char name[32]; const uint8_t *p; size_t rows, deep, each; char kind; size_t size; bool turned; } ImportArray;
LIST(ImportArray, ImportArrays);
/// Every array of the zip, in `m` or in the file itself. Why not begins with "is" or "has". One that cannot be read is an error where `need` has its name, and
/// else is left out.
Why import_arrays(Mem *m, const void *file, size_t n, const char *const *need, size_t many, ImportArrays *out);
double import_at(const ImportArray *a, size_t row, size_t col, size_t k);
/// A number as a float of two bytes, the nearest there is.
uint16_t import_half(float x);
/// The same the other way: np.load reads it. `p` is read when it is written.
Bytes import_npz_of(Mem *m, const ImportArray *of, size_t n);
/// `colored`: whether it has colours. They are a screen's, not the light a .glb's are.
Why import_npz(Mem *mem, const void *file, size_t n, bool *colored, Bytes *glb);
/// A model's file as it was read, for looking at: numpy's becomes the .glb it would have been, with normals (an edge of 50 degrees stays one) and the light's colours, any other stays. Why not begins with "it" or "its".
Why import_over(Mem *mem, Bytes *file);
