#ifndef TRAFFIC_SIMULATOR_H
#define TRAFFIC_SIMULATOR_H

#include <godot_cpp/variant/string.hpp>
#include <vector>
#include "godot_cpp/classes/node2d.hpp" 
#include "godot_cpp/variant/packed_vector2_array.hpp"

namespace godot {

    struct Conexao {
        int id;
        float pos_x;
        float pos_y;
        std::vector<int> ruas_entrada;
        std::vector<int> ruas_saida;
    };

    struct Rua {
        int id;
        godot::String nome;
        int conexao_origem;
        int conexao_destino;
        
        float comprimento;
        float vel_maxima;
        int num_faixas;
        
        std::vector<std::vector<int>> agentes_por_faixa;
    };

    struct PerfilMotorista {
        float aceleracao_max;   // a
        float frenagem_max;     // b
        float tempo_reacao;     // T (Time headway)
        float distancia_min;    // s_0 (Distância de segurança parado)
        float tamanho_veiculo;  // Para calcular colisão

        float fator_polidez;     // p: 0.0 (egoísta) a 1.0 (altruísta)
        float limiar_mudanca;    // a_th: Vantagem mínima para compensar a troca
        float frenagem_segura;
    };
        
    struct Agente {
        // Controle do Object Pool
        bool ativo; 
        
        // Características
        int tipo_do_carro;
        PerfilMotorista perfil;

        // Cinemática (Dados mais acessados)
        float posicao; // Posição 1D ao longo da rua (de 0.0 até Rua.comprimento)
        float velocidade;
        
        // Localização no Grafo
        int rua_atual;
        int faixa;
        int proxima_rua;
        
        // Navegação
        int origem;
        int destino_final;
        // std::vector<int> rota; // Omitido por enquanto, usaremos quando implementarmos roteamento
    };

class TrafficSimulator : public Node2D {
    GDCLASS(TrafficSimulator, Node2D)

private:
    std::vector<Conexao> conexoes;
    std::vector<Rua> ruas;

    // --- OBJECT POOL DOS AGENTES ---
    int capacidade_maxima_agentes;
    std::vector<Agente> pool_agentes;
    std::vector<int> agentes_livres; // Guarda os IDs (índices) dos carros que estão "mortos"

protected:
    static void _bind_methods();

public:
    TrafficSimulator();
    ~TrafficSimulator();

    void atualizar_simulacao(double delta);
    
    // Métodos do Grafo
    int adicionar_conexao(float x, float y);
    int adicionar_rua(String nome, int origem_id, int destino_id, float vel_maxima, int num_faixas, float comprimento = -1.0f);
    void carregar_mapa(String caminho_arquivo);
    void popular_malha(int quantidade_agentes); 
    float calcular_velocidade_curva(int rua_entrada_idx, int rua_saida_idx);


    
    // Métodos da Frota (Object Pool)
    void inicializar_frota(int capacidade);
    int instanciar_agente(int rua_inicial, int faixa_inicial, float pos_inicial, int destino);
    void remover_agente(int agente_id);
    PackedVector2Array get_agentes_posicoes();
    float IDM(int id_agente, int id_frente);
    int get_lider(float pos, int rua, int faixa, int ignorar_id);
    int get_seguidor(float pos, int rua, int faixa, int ignorar_id);
    void processar_mudancas_faixa();


    // Métodos de Visualização
    PackedVector2Array get_conexoes_posicoes();
    PackedVector2Array get_ruas_linhas();
};

} // namespace godot


#endif