#pragma once
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
typedef struct { const char *encoder,*decoder,*joiner; } SherpaOnnxOnlineTransducerModelConfig;
typedef struct { const char *encoder,*decoder; } SherpaOnnxOnlineParaformerModelConfig;
typedef struct { const char *model; } SherpaOnnxOnlineZipformer2CtcModelConfig;
typedef struct { const char *model; } SherpaOnnxOnlineNemoCtcModelConfig;
typedef struct { const char *model; } SherpaOnnxOnlineToneCtcModelConfig;
typedef struct { const char *model_dir; } SherpaOnnxKaldiModelConfig;
typedef struct {
 SherpaOnnxOnlineTransducerModelConfig transducer;
 SherpaOnnxOnlineParaformerModelConfig paraformer;
 SherpaOnnxOnlineZipformer2CtcModelConfig zipformer2_ctc;
 const char *tokens; int32_t num_threads; const char *provider; int32_t debug;
 const char *model_type; const char *modeling_unit; const char *bpe_vocab;
 const char *tokens_buf; int32_t tokens_buf_size;
 SherpaOnnxOnlineNemoCtcModelConfig nemo_ctc;
 SherpaOnnxOnlineToneCtcModelConfig t_one_ctc;
 SherpaOnnxKaldiModelConfig kaldi;
} SherpaOnnxOnlineModelConfig;
typedef struct { int32_t sample_rate,feature_dim; } SherpaOnnxFeatureConfig;
typedef struct { const char *graph; int32_t max_active; } SherpaOnnxOnlineCtcFstDecoderConfig;
typedef struct { const char *dict_dir,*lexicon,*rule_fsts; } SherpaOnnxHomophoneReplacerConfig;
typedef struct {
 SherpaOnnxFeatureConfig feat_config; SherpaOnnxOnlineModelConfig model_config;
 const char *decoding_method; int32_t max_active_paths; int32_t enable_endpoint;
 float rule1_min_trailing_silence,rule2_min_trailing_silence,rule3_min_utterance_length;
 const char *hotwords_file; float hotwords_score;
 SherpaOnnxOnlineCtcFstDecoderConfig ctc_fst_decoder_config;
 const char *rule_fsts,*rule_fars; float blank_penalty;
 const char *hotwords_buf; int32_t hotwords_buf_size;
 SherpaOnnxHomophoneReplacerConfig hr;
} SherpaOnnxOnlineRecognizerConfig;
typedef struct { const char *text; const char *tokens; const char *const *tokens_arr; float *timestamps; int32_t count; const char *json; } SherpaOnnxOnlineRecognizerResult;
typedef struct SherpaOnnxOnlineRecognizer SherpaOnnxOnlineRecognizer;
typedef struct SherpaOnnxOnlineStream SherpaOnnxOnlineStream;
#ifdef __cplusplus
}
#endif
