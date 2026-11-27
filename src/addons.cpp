extern "C" {
  #include <stdio.h>
  #include <stdlib.h>
  #include <unistd.h>
  #include <string.h>
  #include "cl.h"
  #include "cwb/cl/cwb-globals.h" 
  
  #ifndef PCRE2_CODE_UNIT_WIDTH
  #define PCRE2_CODE_UNIT_WIDTH 8
  #endif
  #include <pcre2.h>
}

#include <Rcpp.h>
#include <fstream>
#include <string>
#include <vector>


/* avoid complications with including Rinternals.h */
#define mkString		Rf_mkString
SEXP	 Rf_mkString(const char *);


/* short quasi-header */
Attribute* make_s_attribute(SEXP corpus, SEXP s_attribute, SEXP registry);
Attribute* make_p_attribute(SEXP corpus, SEXP p_attribute, SEXP registry);

  
int region_matrix_to_size(Rcpp::IntegerMatrix matrix){
  int n;
  int size = 0;
  for (n = 0; n < matrix.nrow(); n++){
    size += matrix(n,1) - matrix(n,0) + 1;
  }
  return size;
}


// [[Rcpp::export(name=".decode_s_attribute")]]
Rcpp::StringVector decode_s_attribute(SEXP corpus, SEXP s_attribute, SEXP registry) {
  
  Attribute* att = make_s_attribute(corpus, s_attribute, registry);
  
  int n;
  int att_size = cl_max_struc(att);
  
  Rcpp::StringVector result(att_size);

  for (n = 0; n < att_size; n++) {
    result[n] = cl_struc2str(att, n);
  }
  
  return result;
}


// [[Rcpp::export(name=".get_count_vector")]]
Rcpp::IntegerVector get_count_vector(SEXP corpus, SEXP p_attribute, SEXP registry){
  
  Attribute *att = make_p_attribute(corpus, p_attribute, registry);
  
  int n;
  int max_id = cl_max_id(att);
  Rcpp::IntegerVector count(max_id);
  
  for (n = 0; n < max_id; n++){
    count[n] = cl_id2freq(att, n);
  }
  return count;
}


// [[Rcpp::export(name=".get_region_matrix")]]
Rcpp::IntegerMatrix get_region_matrix(SEXP corpus, SEXP s_attribute, SEXP strucs, SEXP registry){
  
  Attribute* att = make_s_attribute(corpus, s_attribute, registry);
  
  std::vector<int> strucs_int = Rcpp::as<std::vector<int> >(strucs);
  int strucs_length = strucs_int.size();
  int n, start, end;
  
  Rcpp::IntegerMatrix cpos_matrix(strucs_length,2);
  for (n = 0; n < strucs_length; n++){
    if (strucs_int[n] >= 0){
      cl_struc2cpos(att, strucs_int[n], &start, &end);
      cpos_matrix(n,0) = start;
      cpos_matrix(n,1) = end;
    } else {
      cpos_matrix(n,0) = NA_INTEGER;
      cpos_matrix(n,1) = NA_INTEGER;
    }
  }
  return cpos_matrix;
}


// [[Rcpp::export(name=".get_cbow_matrix")]]
Rcpp::IntegerMatrix get_cbow_matrix(SEXP corpus, SEXP p_attribute, SEXP registry, SEXP matrix, SEXP window){
  
  Attribute* att = make_p_attribute(corpus, p_attribute, registry);
  
  int window_size = Rcpp::as<int>(window);
  Rcpp::IntegerMatrix region_matrix(matrix);
  
  int ncol_window_matrix = window_size * 2 + 1;
  int nrow_window_matrix = region_matrix_to_size(region_matrix);

  Rcpp::IntegerMatrix window_matrix(nrow_window_matrix, ncol_window_matrix);
  std::fill(window_matrix.begin(), window_matrix.end(), -1);
  
  int cpos, col, id, region_size, row_to_fill, n;
  int row_base = 0;
  int row = 0;
  for (n = 0; n < region_matrix.nrow(); n++){
    region_size = region_matrix(n,1) - region_matrix(n,0) + 1;
    for (cpos = region_matrix(n,0); cpos <= region_matrix(n,1); cpos++){
      id = cl_cpos2id(att, cpos);
      for (col = 0; col < window_matrix.ncol(); col++){
        row_to_fill = row - col + window_size;
        if (row_to_fill >= row_base && row_to_fill < (row_base + region_size)){
          window_matrix(row_to_fill,col) = id;
        }
      }
      row++;
    }
    row_base = row;
  }
  return window_matrix;
}


// [[Rcpp::export(name=".region_matrix_to_ids")]]
Rcpp::IntegerVector region_matrix_to_ids(SEXP corpus, SEXP p_attribute, SEXP registry, SEXP matrix){
  
  Attribute* att = make_p_attribute(corpus, p_attribute, registry);
  
  Rcpp::IntegerMatrix region_matrix(matrix);
  
  int size = region_matrix_to_size(region_matrix);
  Rcpp::IntegerVector ids(size);
  
  int n, cpos;
  int i = 0;
  for (n = 0; n < region_matrix.nrow(); n++){
    for (cpos = region_matrix(n,0); cpos <= region_matrix(n,1); cpos++){
      ids(i) = cl_cpos2id(att, cpos);
      i++;
    }
  }
  
  return ids;
}


// [[Rcpp::export(name=".ranges_to_cpos")]]
Rcpp::IntegerVector ranges_to_cpos(SEXP ranges){
  
  Rcpp::IntegerMatrix m(ranges);
  int size = region_matrix_to_size(m);
  Rcpp::IntegerVector result(size);
  
  int n, cpos;
  int i = 0;
  for (n = 0; n < m.nrow(); n++){
    for (cpos = m(n,0); cpos <= m(n,1); cpos++){
      result(i) = cpos;
      i++;
    }
  }
  
  return result;
}


// [[Rcpp::export(name=".ids_to_count_matrix")]]
Rcpp::IntegerMatrix ids_to_count_matrix(Rcpp::IntegerVector ids){
  
  Rcpp::IntegerVector count(max(ids) + 1);
  
  int n;
  for (n = 0; n < ids.length(); n++){
    count(ids[n])++;
  }
  
  int filled = 0;
  for (n = 0; n < count.length(); n++){
    if (count[n] > 0){
      filled++;
    }
  }
  
  Rcpp::IntegerMatrix count_matrix(filled,2);
  int i = 0;
  for (n = 0; n < count.length(); n++){
    if (count[n] > 0){
      count_matrix(i,0) = n;
      count_matrix(i,1) = count[n];
      i++;
    }
  }
  
  return count_matrix;
  
}


// [[Rcpp::export(name=".region_matrix_to_count_matrix")]]
Rcpp::IntegerVector region_matrix_to_count_matrix(SEXP corpus, SEXP p_attribute, SEXP registry, SEXP matrix){
  
  Rcpp::IntegerVector ids = region_matrix_to_ids(corpus, p_attribute, registry, matrix);
  Rcpp::IntegerMatrix count_matrix = ids_to_count_matrix(ids);

  return count_matrix;
}


// [[Rcpp::export(name=".region_matrix_context")]]
Rcpp::IntegerMatrix region_matrix_context(SEXP corpus, SEXP registry, Rcpp::IntegerMatrix region_matrix, SEXP p_attribute, SEXP s_attribute, SEXP boundary, int left, int right){
  
  int i, cpos, size, struc_max;
  int ncpos = 0;
  int lb, rb;
  Rcpp::IntegerMatrix context_matrix(region_matrix.nrow(), 2);
  
  Attribute* p_attr = make_p_attribute(corpus, p_attribute, registry);

  if (boundary == R_NilValue){
    
    if (s_attribute == R_NilValue){
      
      size = cl_max_cpos(p_attr);
      int cpos_left, cpos_right;
      
      for (i = 0; i < region_matrix.nrow(); i++){
        
        cpos_left = region_matrix(i,0) - left;
        if (cpos_left >= 0){
          context_matrix(i,0) = cpos_left;
        } else {
          context_matrix(i,0) = 0;
        }
        ncpos += region_matrix(i,0) - context_matrix(i,0);
        
        cpos_right = region_matrix(i,1) + right;
        if (cpos_right < size){
          context_matrix(i,1) = cpos_right;
        } else {
          context_matrix(i,1) = size - 1;
        }
        ncpos += context_matrix(i,1) - region_matrix(i,1);
        ncpos += region_matrix(i,1) - region_matrix(i,0) + 1;
      }
      
    } else {
      
      Attribute* s_attr = make_s_attribute(corpus, s_attribute, registry);
      struc_max = cl_max_struc(s_attr);
      int struc_match_left, struc_match_right, struc_left, struc_right;
      
      for (i = 0; i < region_matrix.nrow(); i++){
        
        struc_match_left = cl_cpos2struc(s_attr, region_matrix(i, 0));
        if (region_matrix(i,0) == region_matrix(i,1)){
          struc_match_right = struc_match_left;
        } else {
          struc_match_right = cl_cpos2struc(s_attr, region_matrix(i, 1));
        }

        struc_left = struc_match_left - left;
        if (struc_left < 0) struc_left = 0;
        
        cl_struc2cpos(s_attr, struc_left, &lb, &rb);
        
        if (lb == region_matrix(i,0)){
          context_matrix(i,0) = NA_INTEGER;
        } else {
          context_matrix(i,0) = lb;
          ncpos += region_matrix(i,0) - lb;
        }
        
        
        struc_right = struc_match_right + right;
        if (struc_right > struc_max) struc_right = struc_max;
          
        cl_struc2cpos(s_attr, struc_right, &lb, &rb);
        
        if (rb == region_matrix(i,1)){
          context_matrix(i,1) = NA_INTEGER;
        } else {
          context_matrix(i,1) = rb;
          ncpos += rb - region_matrix(i,1);
        }
        
        
        ncpos += region_matrix(i,1) - region_matrix(i,0) + 1;
      }
      
    }
    
  } else {
    
    int struc_boundary_node, lb_boundary, rb_boundary;
    Attribute* limit = make_s_attribute(corpus, boundary, registry);

    if (s_attribute == R_NilValue){
      
      SEXP default_p_attr = Rf_mkChar(CWB_DEFAULT_ATT_NAME);
      Attribute* p_attr = make_p_attribute(corpus, default_p_attr, registry);
      size = cl_max_cpos(p_attr);
      int cpos_left, cpos_right;
      
      for (i = 0; i < region_matrix.nrow(); i++){
        
        cpos_left = region_matrix(i,0) - left;
        
        struc_boundary_node = cl_cpos2struc(limit, region_matrix(i, 0));
        if (cpos_left >= 0){
          cl_struc2cpos(limit, struc_boundary_node, &lb_boundary, &rb_boundary);
          if (lb_boundary == region_matrix(i,0)){
            context_matrix(i,0) = NA_INTEGER;
          } else if (lb_boundary > cpos_left){
            context_matrix(i,0) = lb_boundary;
            ncpos += region_matrix(i,0) - lb_boundary;
          } else {
            context_matrix(i,0) = cpos_left;
            ncpos += region_matrix(i,0) - cpos_left;
          }
        } else {
          context_matrix(i,0) = NA_INTEGER;
        }
        
        cpos_right = region_matrix(i,1) + right;
        if (cpos_right < size){
          cl_struc2cpos(limit, struc_boundary_node, &lb_boundary, &rb_boundary);
          if (rb_boundary == region_matrix(i,1)){
            context_matrix(i,1) = NA_INTEGER;
          } else if (rb_boundary < cpos_right){
            context_matrix(i,1) = rb_boundary;
            ncpos += rb_boundary - region_matrix(i,1);
          } else {
            context_matrix(i,1) = cpos_right;
            ncpos += cpos_right - region_matrix(i,1);
          }
        } else {
          context_matrix(i,1) = NA_INTEGER;
        }
        ncpos += region_matrix(i,1) - region_matrix(i,0) + 1;
      }
      
    } else {
      
      Attribute* s_attr = make_s_attribute(corpus, s_attribute, registry);
      struc_max = cl_max_struc(s_attr);
      int struc_match_left, struc_match_right, struc_left, struc_right;
      
      for (i = 0; i < region_matrix.nrow(); i++){
        
        struc_match_left = cl_cpos2struc(s_attr, region_matrix(i, 0));
        if (region_matrix(i,0) == region_matrix(i,1)){
          struc_match_right = struc_match_left;
        } else {
          struc_match_right = cl_cpos2struc(s_attr, region_matrix(i, 1));
        }
        
        struc_boundary_node = cl_cpos2struc(limit, region_matrix(i, 0));
        
        struc_left = struc_match_left - left;
        if (struc_left < 0) struc_left = 0;
        
        cl_struc2cpos(s_attr, struc_left, &lb, &rb);
        cl_struc2cpos(limit, struc_boundary_node, &lb_boundary, &rb_boundary);
        
        if (lb_boundary == region_matrix(i,0)){
          context_matrix(i,0) = NA_INTEGER;
        } else if (lb_boundary > lb){
          context_matrix(i,0) = lb_boundary;
          ncpos += region_matrix(i,0) - lb_boundary;
        } else {
          context_matrix(i,0) = lb;
          ncpos += region_matrix(i,0) - lb;
        }
        
        struc_right = struc_match_right + right;
        if (struc_right > struc_max) struc_right = struc_max;
        
        cl_struc2cpos(s_attr, struc_right, &lb, &rb);
        cl_struc2cpos(limit, struc_boundary_node, &lb_boundary, &rb_boundary);
        
        if (rb_boundary == region_matrix(i,1)){
          context_matrix(i,1) = NA_INTEGER;
        } else if (rb_boundary < rb){
          context_matrix(i,1) = rb_boundary;
          ncpos += rb_boundary - region_matrix(i,1);
        } else {
          context_matrix(i,1) = rb;
          ncpos += rb - region_matrix(i,1);
        }
        
        
        ncpos += region_matrix(i,1) - region_matrix(i,0) + 1;
      }
    }
  }

  Rcpp::IntegerMatrix cpos_matrix(ncpos, 4);
  int k = 0;
  
  for (i = 0; i < region_matrix.nrow(); i++){
    if (context_matrix(i,0) != NA_INTEGER){
      for (cpos = context_matrix(i,0); cpos < region_matrix(i,0); cpos++){
        cpos_matrix(k,0) = cpos - region_matrix(i,0);
        cpos_matrix(k,1) = cpos;
        cpos_matrix(k,2) = i + 1;
        cpos_matrix(k,3) = cl_cpos2id(p_attr, cpos);
        k++;
      }
    }
    for (cpos = region_matrix(i,0); cpos <= region_matrix(i,1); cpos++){
      cpos_matrix(k,0) = 0;
      cpos_matrix(k,1) = cpos;
      cpos_matrix(k,2) = i + 1;
      cpos_matrix(k,3) = cl_cpos2id(p_attr, cpos);
      k++;
    }
    if (context_matrix(i,1) != NA_INTEGER){
      for (cpos = region_matrix(i,1) + 1; cpos <= context_matrix(i,1); cpos++){
        cpos_matrix(k,0) = cpos - region_matrix(i,1);
        cpos_matrix(k,1) = cpos;
        cpos_matrix(k,2) = i + 1;
        cpos_matrix(k,3) = cl_cpos2id(p_attr, cpos);
        k++;
      }
    }
  }

  return cpos_matrix;
}

//' Get min and max strucs of s-attribute present in region
//' 
//' Look up the minimum and maximum struc of a s-attribute within a region,
//' including scenario of nested s-attributes. If there are no regions of the
//' s-attribute within the region, `NA` values are returned.
//' 
//' 
//' @param corpus ID of a CWB corpus.
//' @param registry Path of the registry directory. If `NULL` (default), value
//'   of environment variable 'CORPUS_REGISTRY' will be used.
//' @param s_attribute Name of structural attribute. The attribute may be
//'   nested.
//' @param region Vector with left and right corpus position of region.
//' @return Depending whether input is a vector (argument `region`) or a matrix
//' (argument `region_matrix`), a vector or a matrix.
//' @param region_matrix A two-column `matrix` with regions, left corpus
//'   positions in column 1, right corpus positions in column 2.
//' @rdname regions_to_strucs
// [[Rcpp::export]]
Rcpp::IntegerMatrix region_matrix_to_struc_matrix(SEXP corpus, SEXP s_attribute, Rcpp::IntegerMatrix region_matrix, SEXP registry = R_NilValue){
  
  if (registry == R_NilValue) registry = mkString(getenv("CORPUS_REGISTRY"));
  Attribute* att = make_s_attribute(corpus, s_attribute, registry);
  
  Rcpp::IntegerMatrix struc_matrix(region_matrix.nrow(), 2);
  Rcpp::IntegerMatrix regions = clone(region_matrix);
  int i;    
  
  for (i = 0; i < regions.nrow(); i++){
    
    if (regions(i,0) > regions(i,1)){
      struc_matrix(i,0) = NA_INTEGER;
      struc_matrix(i,1) = NA_INTEGER;
      continue;
    }

    while (true){
      struc_matrix(i,0) = cl_cpos2struc(att, regions(i,0));
      if (struc_matrix(i,0) >= 0) break;
      if (regions(i,0) >= regions(i,1)) break;
      regions(i,0)++;
    };
    
    while (true){
      struc_matrix(i,1) = cl_cpos2struc(att, regions(i,1));
      if (struc_matrix(i,1) >= 0) break;
      if (regions(i,1) < regions(i,0)) break;
      regions(i,1)--;
    };
    
    if (struc_matrix(i,0) < 0) struc_matrix(i,0) = NA_INTEGER;
    if (struc_matrix(i,1) < 0) struc_matrix(i,1) = NA_INTEGER;
  }
  
  return struc_matrix;
}


//' @rdname regions_to_strucs
// [[Rcpp::export]]
Rcpp::IntegerVector region_to_strucs(SEXP corpus, SEXP s_attribute, Rcpp::IntegerVector region, SEXP registry = R_NilValue){
  
  /* The default case is you want to get a struc matrix for a region matrix,
   * so to keep the times the attribute is instantiated to a minimum, 
   * this simple case maps arguments on the more complex case */
  
  Rcpp::IntegerMatrix region_matrix(1,2);
  Rcpp::IntegerMatrix struc_matrix;
  Rcpp::IntegerVector strucs(2);
  
  region_matrix(0,0) = region(0);
  region_matrix(0,1) = region(1);
  
  struc_matrix = region_matrix_to_struc_matrix(
    corpus,
    s_attribute,
    region_matrix,
    registry
  );
  
  strucs(0) = struc_matrix(0,0);
  strucs(1) = struc_matrix(0,1);
  
  return strucs;
}

/* Write a string as the body of a JSON string literal (without the enclosing
 * quotes) to the output stream. Characters that JSON requires to be escaped
 * are escaped. If latin1 is true, bytes >= 0x80 are converted to UTF-8,
 * otherwise input is assumed to be UTF-8 and passed through unchanged. */
static void json_write_escaped(std::ostream& out, const char* s, bool latin1){
  for (const unsigned char* p = (const unsigned char*) s; *p; ++p){
    switch (*p){
      case '"':  out << "\\\""; break;
      case '\\': out << "\\\\"; break;
      case '\n': out << "\\n"; break;
      case '\r': out << "\\r"; break;
      case '\t': out << "\\t"; break;
      case '\b': out << "\\b"; break;
      case '\f': out << "\\f"; break;
      default:
        if (*p < 0x20){
          char buf[7];
          snprintf(buf, sizeof buf, "\\u%04x", (unsigned int) *p);
          out << buf;
        } else if (latin1 && *p >= 0x80){
          out << (char) (0xC0 | (*p >> 6));
          out << (char) (0x80 | (*p & 0x3F));
        } else {
          out << (char) *p;
        }
    }
  }
}


// [[Rcpp::export(name=".region_matrix_to_jsonl")]]
int region_matrix_to_jsonl(SEXP corpus, SEXP p_attribute, SEXP registry, Rcpp::IntegerMatrix matrix, SEXP id, Rcpp::StringVector s_attributes, std::string filename, bool latin1, bool append, std::string collapse){

  int n_regions = matrix.nrow();
  if (Rf_length(id) != n_regions) Rcpp::stop("length of id needs to be identical with number of rows of matrix");
  bool id_is_character = TYPEOF(id) == STRSXP;
  if (!id_is_character && TYPEOF(id) != INTSXP) Rcpp::stop("id needs to be an integer or a character vector");

  /* resolve attributes once, not for every region */
  Attribute* p_att = make_p_attribute(corpus, p_attribute, registry);
  if (p_att == NULL) Rcpp::stop("p-attribute not available");

  int n_s_attr = s_attributes.size();
  std::vector<Attribute*> s_atts(n_s_attr);
  std::vector<bool> s_has_values(n_s_attr);
  std::vector<std::string> s_names(n_s_attr);
  for (int k = 0; k < n_s_attr; k++){
    s_atts[k] = make_s_attribute(corpus, Rcpp::wrap(s_attributes(k)), registry);
    if (s_atts[k] == NULL) Rcpp::stop("s-attribute not available");
    s_has_values[k] = cl_struc_values(s_atts[k]) > 0;
    s_names[k] = Rcpp::as<std::string>(s_attributes(k));
  }

  std::ios_base::openmode mode = std::ios::out | std::ios::binary;
  if (append) mode |= std::ios::app;
  std::ofstream out(filename.c_str(), mode);
  if (!out) Rcpp::stop("cannot open file for writing: " + filename);

  int i, k, cpos, struc;
  const char* str;

  for (i = 0; i < n_regions; i++){
    if (i % 10000 == 0) Rcpp::checkUserInterrupt();

    int left = matrix(i,0);
    int right = matrix(i,1);
    if (left == NA_INTEGER || right == NA_INTEGER || left > right){
      out.close();
      Rcpp::stop("invalid region in row %d of matrix", i + 1);
    }

    /* id */
    out << "{\"id\":";
    if (id_is_character){
      SEXP id_el = STRING_ELT(id, i);
      if (id_el == NA_STRING){
        out << "null";
      } else {
        out << '"';
        json_write_escaped(out, CHAR(id_el), false);
        out << '"';
      }
    } else {
      int id_int = INTEGER(id)[i];
      if (id_int == NA_INTEGER) out << "null"; else out << id_int;
    }

    out << ",\"cpos_left\":" << left << ",\"cpos_right\":" << right;

    /* values of s-attributes, looked up at the left corpus position */
    for (k = 0; k < n_s_attr; k++){
      out << ",\"";
      json_write_escaped(out, s_names[k].c_str(), false);
      out << "\":";
      struc = cl_cpos2struc(s_atts[k], left);
      if (struc < 0){
        out << "null";
      } else if (!s_has_values[k]){
        out << struc;
      } else {
        str = cl_struc2str(s_atts[k], struc);
        if (str == NULL){
          out << "null";
        } else {
          out << '"';
          json_write_escaped(out, str, latin1);
          out << '"';
        }
      }
    }

    /* text */
    out << ",\"text\":\"";
    for (cpos = left; cpos <= right; cpos++){
      if (cpos > left) json_write_escaped(out, collapse.c_str(), false);
      str = cl_cpos2str(p_att, cpos);
      if (str != NULL) json_write_escaped(out, str, latin1);
    }
    out << "\"}\n";

    if (!out){
      Rcpp::stop("writing to file failed: " + filename);
    }
  }

  out.close();
  return n_regions;
}
