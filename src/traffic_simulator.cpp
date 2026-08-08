#include "traffic_simulator.h"
#include "godot_cpp/core/class_db.hpp"
#include "godot_cpp/variant/utility_functions.hpp"
#include "godot_cpp/classes/file_access.hpp"
#include "godot_cpp/variant/packed_string_array.hpp"
#include <cmath>
#include <algorithm>
#include <random>

using namespace godot;

void TrafficSimulator::_bind_methods() {
    ClassDB::bind_method(D_METHOD("get_conexoes_posicoes"), &TrafficSimulator::get_conexoes_posicoes);
    ClassDB::bind_method(D_METHOD("get_ruas_linhas"), &TrafficSimulator::get_ruas_linhas);

    ClassDB::bind_method(D_METHOD("carregar_mapa", "caminho_arquivo"), &TrafficSimulator::carregar_mapa);
    ClassDB::bind_method(D_METHOD("get_agentes_posicoes"), &TrafficSimulator::get_agentes_posicoes);

    ClassDB::bind_method(D_METHOD("atualizar_simulacao", "delta"), &TrafficSimulator::atualizar_simulacao);

    ClassDB::bind_method(D_METHOD("popular_malha", "quantidade_agentes"), &TrafficSimulator::popular_malha);
}

TrafficSimulator::TrafficSimulator() {
   
}

TrafficSimulator::~TrafficSimulator() {}

void TrafficSimulator::popular_malha(int quantidade) {
    if (ruas.empty()) {
        UtilityFunctions::print("Aviso: O mapa precisa ser carregado antes de popular a malha.");
        return;
    }

    inicializar_frota(quantidade);

    // Configuração do gerador de números aleatórios do C++
    std::random_device rd;
    std::mt19937 gen(rd());
    
    // Distribuição para escolher uma rua aleatória
    std::uniform_int_distribution<> dist_rua(0, ruas.size() - 1);
    
    // Distribuição para a posição (de 0.0 até 1.0, que multiplicaremos pelo comprimento)
    std::uniform_real_distribution<float> dist_pos(0.0f, 1.0f);

    int carros_criados = 0;

    for (int i = 0; i < quantidade; i++) {
        int rua_idx = dist_rua(gen);
        Rua& r = ruas[rua_idx];

        if (r.num_faixas <= 0) continue;

        // Escolhe uma faixa aleatória dentro da rua sorteada
        std::uniform_int_distribution<> dist_faixa(0, r.num_faixas - 1);
        int faixa_idx = dist_faixa(gen);

        // Escolhe uma posição aleatória ao longo da via
        float pos_inicial = dist_pos(gen) * r.comprimento;

        // Instancia o agente
        int id = instanciar_agente(rua_idx, faixa_idx, pos_inicial, 0);
        
        if (id != -1) {
            // Se quiser que os carros já nasçam com a velocidade da via para evitar engavetamentos iniciais
            pool_agentes[id].velocidade = r.vel_maxima; 
            carros_criados++;
        }
    }

    UtilityFunctions::print("Foram instanciados ", carros_criados, " agentes na malha!");
}

int TrafficSimulator::adicionar_conexao(float x, float y) {
    int novo_id = static_cast<int>(conexoes.size());
    Conexao c;
    c.id = novo_id;
    c.pos_x = x;
    c.pos_y = y;
    conexoes.push_back(c);
    return novo_id;
}

int TrafficSimulator::adicionar_rua(String nome, int origem_id, int destino_id, float vel_maxima, int num_faixas, float comprimento) {
    // Validação básica dos IDs das conexões
    if (origem_id < 0 || origem_id >= conexoes.size() || destino_id < 0 || destino_id >= conexoes.size()) {
        UtilityFunctions::print("Erro: Tentativa de criar rua com nó de origem ou destino inválido.");
        return -1;
    }

    int novo_id = static_cast<int>(ruas.size());
    Rua r;
    r.id = novo_id;
    r.nome = nome;
    r.conexao_origem = origem_id;
    r.conexao_destino = destino_id;
    r.vel_maxima = vel_maxima;
    r.num_faixas = num_faixas;

    // Redimensiona o vetor para ter o número correto de faixas
    r.agentes_por_faixa.resize(num_faixas);

    // Se o comprimento não foi informado, calcula a distância euclidiana espacial
    if (comprimento <= 0.0f) {
        float dx = conexoes[destino_id].pos_x - conexoes[origem_id].pos_x;
        float dy = conexoes[destino_id].pos_y - conexoes[origem_id].pos_y;
        r.comprimento = std::sqrt(dx * dx + dy * dy);
    } else {
        r.comprimento = comprimento;
    }

    // Registra a rua no vetor da lista de ruas
    ruas.push_back(r);

    // Conecta automaticamente as referências no Grafo (Nó de Saída e Nó de Entrada)
    conexoes[origem_id].ruas_saida.push_back(novo_id);
    conexoes[destino_id].ruas_entrada.push_back(novo_id);

    return novo_id;
}

PackedVector2Array TrafficSimulator::get_conexoes_posicoes() {
    PackedVector2Array posicoes;
    for (const Conexao& c : conexoes) {
        posicoes.push_back(Vector2(c.pos_x, c.pos_y));
    }
    return posicoes;
}

PackedVector2Array TrafficSimulator::get_ruas_linhas() {
    PackedVector2Array linhas;
    for (const Rua& r : ruas) {
        Conexao origem = conexoes[r.conexao_origem];
        Conexao destino = conexoes[r.conexao_destino];
        linhas.push_back(Vector2(origem.pos_x, origem.pos_y));
        linhas.push_back(Vector2(destino.pos_x, destino.pos_y));
    }
    return linhas;
}

void TrafficSimulator::carregar_mapa(String caminho_arquivo) {
    // Tenta abrir o arquivo em modo de leitura
    Ref<FileAccess> file = FileAccess::open(caminho_arquivo, FileAccess::READ);
    
    if (file.is_null()) {
        UtilityFunctions::print("ERRO: Nao foi possivel abrir o arquivo ", caminho_arquivo);
        return;
    }

    // Limpa os vetores caso o mapa esteja sendo recarregado
    conexoes.clear();
    ruas.clear();

    // LER CONEXÕES
    String linha = file->get_line().strip_edges();
    int n_conexoes = linha.to_int();

    for (int i = 0; i < n_conexoes; ++i) {
        linha = file->get_line().strip_edges();
        // Remove colchetes
        linha = linha.replace("[", "").replace("]", "");
        
        // Separa pela vírgula
        PackedStringArray partes = linha.split(",");
        if (partes.size() >= 2) {
            float x = partes[0].to_float();
            float y = partes[1].to_float();
            adicionar_conexao(x, y);
        }
    }

    // LER RUAS
    linha = file->get_line().strip_edges();
    int n_ruas = linha.to_int();

    for (int i = 0; i < n_ruas; ++i) {
        linha = file->get_line().strip_edges();
        // Remove colchetes e as aspas do nome
        linha = linha.replace("[", "").replace("]", "").replace("\"", "");
        
        PackedStringArray partes = linha.split(",");
        if (partes.size() >= 5) {
            String nome = partes[0].strip_edges();
            int origem = partes[1].to_int();
            int destino = partes[2].to_int();
            float vel = partes[3].to_float();
            int faixas = partes[4].to_int();
            
            adicionar_rua(nome, origem, destino, vel, faixas);
        }
    }

    UtilityFunctions::print("Mapa carregado com sucesso: ", conexoes.size(), " conexoes e ", ruas.size(), " ruas.");
}

void TrafficSimulator::inicializar_frota(int capacidade) {
    capacidade_maxima_agentes = capacidade;
    pool_agentes.resize(capacidade);
    
    // Todos começam livres. Preenchemos a lista de trás pra frente
    agentes_livres.reserve(capacidade);
    for (int i = capacidade - 1; i >= 0; i--) {
        pool_agentes[i].ativo = false;
        agentes_livres.push_back(i);
    }
}

int TrafficSimulator::instanciar_agente(int rua_inicial, int faixa_inicial, float pos_inicial, int destino) {
    // Verifica se a piscina está cheia
    if (agentes_livres.empty()) {
        UtilityFunctions::print("Aviso: Limite de agentes atingido!");
        return -1;
    }

    // Pega um ID livre (pop_back é muito rápido)
    int novo_id = agentes_livres.back();
    agentes_livres.pop_back();

    // Ressuscita e configura o agente com os dados do esboço
    Agente& a = pool_agentes[novo_id];
    a.ativo = true;
    a.posicao = pos_inicial;
    a.velocidade = 0.0f; // Começa parado
    a.rua_atual = rua_inicial;
    a.faixa = faixa_inicial;
    a.destino_final = destino;
    
    // Perfil básico padrão
    a.tipo_do_carro = 0; // 0 = Passeio
    a.perfil.aceleracao_max = 2.0f;
    a.perfil.frenagem_max = 4.0f;
    a.perfil.tamanho_veiculo = 4.5f;
    a.perfil.tempo_reacao = 1.5f;
    a.perfil.distancia_min = 2.0f;
    a.perfil.fator_polidez =0.5f; 
    a.perfil.frenagem_segura = 2.0f; 
    a.perfil.limiar_mudanca =0.2f;

    // Registra o carro na lista de agentes da rua atual
    ruas[rua_inicial].agentes_por_faixa[faixa_inicial].push_back(novo_id);

    return novo_id;
}

void TrafficSimulator::remover_agente(int agente_id) {
    if (!pool_agentes[agente_id].ativo) return; //
    
    Agente& a = pool_agentes[agente_id];
    
    // Remove o carro da lista da rua atual usando o Erase-Remove Idiom
    auto& lista = ruas[a.rua_atual].agentes_por_faixa[a.faixa]; 
    lista.erase(std::remove(lista.begin(), lista.end(), agente_id), lista.end());

    // Marca como morto e devolve para a lista de livres
    a.ativo = false;
    agentes_livres.push_back(agente_id); 
}

PackedVector2Array TrafficSimulator::get_agentes_posicoes() {
    PackedVector2Array posicoes;
    
    // Configuração visual: quantos pixels de distância lateral entre as faixas
    float largura_faixa_visual = 5.0f; 

    // Varre o Object Pool inteiro
    for (int i = 0; i < capacidade_maxima_agentes; i++) {
        if (pool_agentes[i].ativo) {
            const Agente& a = pool_agentes[i];
            const Rua& r = ruas[a.rua_atual];
            const Conexao& c_origem = conexoes[r.conexao_origem];
            const Conexao& c_destino = conexoes[r.conexao_destino];

            // 1. Calcula o 't' da interpolação longitudinal (0.0 a 1.0)
            float t = 0.0f;
            if (r.comprimento > 0.0f) {
                t = a.posicao / r.comprimento;
            }

            // Posição base (exatamente sobre a linha desenhada no Godot)
            float px = c_origem.pos_x + (c_destino.pos_x - c_origem.pos_x) * t;
            float py = c_origem.pos_y + (c_destino.pos_y - c_origem.pos_y) * t;

            // 2. Desvio Ortogonal (Offset) para ruas com mais de 1 faixa
            if (r.num_faixas > 1) {
                // Vetor direção
                float dx = c_destino.pos_x - c_origem.pos_x;
                float dy = c_destino.pos_y - c_origem.pos_y;
                
                float comprimento_visual = std::sqrt(dx * dx + dy * dy);
                
                // Evita divisão por zero se a rua for um ponto (bug de mapa)
                if (comprimento_visual > 0.001f) { 
                    // Vetor unitário (normalizado)
                    float ux = dx / comprimento_visual;
                    float uy = dy / comprimento_visual;

                    // Vetor normal (rotacionado 90 graus)
                    float nx = -uy;
                    float ny = ux;

                    // Fator para centralizar as faixas. 
                    // Exemplo para 2 faixas (a.faixa = 0 e 1): multiplica por -0.5 e +0.5
                    // Exemplo para 3 faixas (a.faixa = 0, 1 e 2): multiplica por -1.0, 0.0 e +1.0
                    float fator_centralizacao = static_cast<float>(a.faixa) - ((r.num_faixas - 1) / 2.0f);
                    
                    // Aplica o desvio na coordenada final
                    px += nx * fator_centralizacao * largura_faixa_visual;
                    py += ny * fator_centralizacao * largura_faixa_visual;
                }
            }

            posicoes.push_back(Vector2(px, py));
        }
    }
    return posicoes;
}

float TrafficSimulator::IDM(int id_agente, int id_frente) {
    Agente& i = pool_agentes[id_agente];
    Rua& rua_atual = ruas[i.rua_atual];
    
    float a = i.perfil.aceleracao_max;
    float b = i.perfil.frenagem_max;
    float T = i.perfil.tempo_reacao;
    float s0 = i.perfil.distancia_min;
    float v0 = ruas[i.rua_atual].vel_maxima;
    float v = i.velocidade;

    // Termo de aceleração em via livre
    float termo_livre = 1.0f - std::pow(v / v0, 4.0f);
    float dist_cruzamento = rua_atual.comprimento - i.posicao;
    float vel_curva = calcular_velocidade_curva(i.rua_atual, i.proxima_rua);

    if (id_frente == -1) {
        // Interage com o cruzamento como se fosse um carro!
        float delta_v_virtual = i.velocidade - vel_curva;
        
        // Se a velocidade da curva for menor que a do carro, o IDM calcula a frenagem
        if (delta_v_virtual > 0.0f) {
            float s_star = s0 + (v * T) + ((v * delta_v_virtual) / (2.0f * std::sqrt(a * b)));
            float termo_interacao = std::pow(s_star / dist_cruzamento, 2.0f);
            return a * (termo_livre - termo_interacao);
        }
        
        return a * termo_livre; // Caminho livre e reto, acelera normal
    }

    // Se há carro na frente, calcula a interação
    Agente& frente = pool_agentes[id_frente];
    
    float delta_v = v - frente.velocidade;
    // Distância real entre os parachoques
    float s = frente.posicao - i.posicao - frente.perfil.tamanho_veiculo;
    
    
    // Trava de segurança para evitar divisão por zero se houver bug de colisão
    if (s <= 0.001f) s = 0.001f;

    // Distância desejada (s*)
    float s_star = s0 + (v * T) + ((v * delta_v) / (2.0f * std::sqrt(a * b)));
    if (s_star < 0.0f) s_star = 0.0f; // s* físico não pode ser negativo

    float termo_interacao = std::pow(s_star / s, 2.0f);

    return a * (termo_livre - termo_interacao);
}

void TrafficSimulator::atualizar_simulacao(double delta) {
    // Vetor temporário para guardar a decisão de aceleração deste frame
    std::vector<float> aceleracoes(capacidade_maxima_agentes, 0.0f);
    
    processar_mudancas_faixa();

    // Passo 1: PERCEBER E DECIDIR
    for (int i = 0; i < capacidade_maxima_agentes; i++) {
        if (pool_agentes[i].ativo) {
            int id_frente = get_lider(pool_agentes[i].posicao, pool_agentes[i].rua_atual, pool_agentes[i].faixa, i);
            aceleracoes[i] = IDM(i, id_frente);
        }
    }

    // Passo 2: AGIR (Integração de Euler)
    for (int i = 0; i < capacidade_maxima_agentes; i++) { //[cite: 5]
        if (pool_agentes[i].ativo) { //[cite: 5]
            Agente& a = pool_agentes[i]; //[cite: 5]
            
            a.velocidade += aceleracoes[i] * delta; //[cite: 5]
            
            if (a.velocidade < 0.0f) a.velocidade = 0.0f; //[cite: 5]
            
            a.posicao += a.velocidade * delta; //[cite: 5]

            // --- LÓGICA DE CRUZAMENTO (FIM DE RUA) ---
            float comprimento_atual = ruas[a.rua_atual].comprimento; //[cite: 5]
            
            if (a.posicao > comprimento_atual) {
                // Descobre em qual cruzamento o carro chegou
                int conexao_id = ruas[a.rua_atual].conexao_destino; //[cite: 5]
                Conexao& cruzamento = conexoes[conexao_id]; //[cite: 5]

                // Verifica se é um beco sem saída (não há ruas de saída)
                if (cruzamento.ruas_saida.empty()) { //[cite: 5]
                    remover_agente(i); // Some com o carro da simulação
                } else {
                    // Random Walk: Escolhe uma rua de saída aleatória
                    int num_saidas = cruzamento.ruas_saida.size(); //[cite: 5]
                    int rua_escolhida = cruzamento.ruas_saida[std::rand() % num_saidas]; //[cite: 5]
                    
                    Rua& nova_rua = ruas[rua_escolhida]; //[cite: 5]

                    // 1. Remove da rua velha
                    auto& lista_velha = ruas[a.rua_atual].agentes_por_faixa[a.faixa]; //[cite: 5]
                    lista_velha.erase(std::remove(lista_velha.begin(), lista_velha.end(), i), lista_velha.end());

                    // 2. Transfere os dados lógicos do Agente
                    a.rua_atual = rua_escolhida;
                    
                    // Desconta o tamanho da rua velha para conservar a inércia do movimento
                    a.posicao -= comprimento_atual; 
                    
                    // Prevenção de bug: se a rua nova tiver menos faixas, joga o carro para a faixa limite
                    if (a.faixa >= nova_rua.num_faixas) { //[cite: 5]
                        a.faixa = nova_rua.num_faixas - 1; //[cite: 5]
                    }

                    // 3. Adiciona na rua nova
                    nova_rua.agentes_por_faixa[a.faixa].push_back(i); //[cite: 5]
                }
            }
        }
    }
}

int TrafficSimulator::get_lider(float pos, int rua, int faixa, int ignorar_id) {
    std::vector<int>& lista = ruas[rua].agentes_por_faixa[faixa];
    int id_frente = -1;
    float menor_dist = 999999.0f;

    for (int outro_id : lista) {
        if (outro_id == ignorar_id) continue;
        float dist = pool_agentes[outro_id].posicao - pos;
        if (dist > 0.0f && dist < menor_dist) {
            menor_dist = dist;
            id_frente = outro_id;
        }
    }
    return id_frente;
}

int TrafficSimulator::get_seguidor(float pos, int rua, int faixa, int ignorar_id) {
    std::vector<int>& lista = ruas[rua].agentes_por_faixa[faixa];
    int id_tras = -1;
    float menor_dist = 999999.0f;

    for (int outro_id : lista) {
        if (outro_id == ignorar_id) continue;
        float dist = pos - pool_agentes[outro_id].posicao;
        if (dist > 0.0f && dist < menor_dist) {
            menor_dist = dist;
            id_tras = outro_id;
        }
    }
    return id_tras;
}


void TrafficSimulator::processar_mudancas_faixa() {
    for (int i = 0; i < capacidade_maxima_agentes; i++) {
        if (!pool_agentes[i].ativo) continue;
        
        Agente& eu = pool_agentes[i];
        int rua_idx = eu.rua_atual;
        Rua& rua = ruas[rua_idx];
        
        // Se a rua só tem 1 faixa, não há para onde mudar
        if (rua.num_faixas <= 1) continue;

        int faixa_atual = eu.faixa;
        
        // Determina quais faixas vizinhas podemos avaliar
        std::vector<int> faixas_alvo;
        if (faixa_atual > 0) faixas_alvo.push_back(faixa_atual - 1);
        if (faixa_atual < rua.num_faixas - 1) faixas_alvo.push_back(faixa_atual + 1);

        // Identifica quem está perto de mim na minha faixa atual
        int lider_atual = get_lider(eu.posicao, rua_idx, faixa_atual, i);
        int seguidor_atual = get_seguidor(eu.posicao, rua_idx, faixa_atual, i);

        // Acelerações na situação ATUAL
        float a_c = IDM(i, lider_atual);
        float a_o = (seguidor_atual != -1) ? IDM(seguidor_atual, i) : 0.0f;

        bool mudou = false;

        for (int faixa_alvo : faixas_alvo) {
            if (mudou) break;

            int novo_lider = get_lider(eu.posicao, rua_idx, faixa_alvo, i);
            int novo_seguidor = get_seguidor(eu.posicao, rua_idx, faixa_alvo, i);

            // Aceleração do novo seguidor se eu entrar na frente dele
            float a_n_futura = (novo_seguidor != -1) ? IDM(novo_seguidor, i) : 0.0f;

            // 1. CRITÉRIO DE SEGURANÇA
            // O novo seguidor teria que frear mais forte do que a frenagem segura?
            if (a_n_futura < -eu.perfil.frenagem_segura) {
                continue; // Troca abortada por perigo de acidente
            }

            // Acelerações FUTURAS
            float a_c_futura = IDM(i, novo_lider);
            float a_o_futura = (seguidor_atual != -1) ? IDM(seguidor_atual, lider_atual) : 0.0f;
            float a_n_atual = (novo_seguidor != -1) ? IDM(novo_seguidor, novo_lider) : 0.0f;

            // 2. CRITÉRIO DE INCENTIVO
            // Vantagem = (Meu Ganho) + p * (Ganho do antigo seguidor + Ganho do novo seguidor)
            float ganho_eu = a_c_futura - a_c;
            float ganho_outros = (a_o_futura - a_o) + (a_n_futura - a_n_atual);
            
            float vantagem_total = ganho_eu + (eu.perfil.fator_polidez * ganho_outros);

            if (vantagem_total > eu.perfil.limiar_mudanca) {
                // Executar Mudança de Faixa!
                
                // Remove o carro do vetor da faixa velha (Erase-Remove Idiom do C++)
                auto& lista_velha = rua.agentes_por_faixa[faixa_atual];
                lista_velha.erase(std::remove(lista_velha.begin(), lista_velha.end(), i), lista_velha.end());
                
                // Adiciona o carro na faixa nova e atualiza o agente
                rua.agentes_por_faixa[faixa_alvo].push_back(i);
                eu.faixa = faixa_alvo;
                
                mudou = true;
            }
        }
    }
}

float TrafficSimulator::calcular_velocidade_curva(int rua_entrada_idx, int rua_saida_idx) {
    if (rua_entrada_idx == rua_saida_idx) return ruas[rua_entrada_idx].vel_maxima;

    Rua& r_in = ruas[rua_entrada_idx];
    Rua& r_out = ruas[rua_saida_idx];

    // Vetor Diretor da Rua de Entrada (A -> B)
    float dx_in = conexoes[r_in.conexao_destino].pos_x - conexoes[r_in.conexao_origem].pos_x;
    float dy_in = conexoes[r_in.conexao_destino].pos_y - conexoes[r_in.conexao_origem].pos_y;
    
    // Vetor Diretor da Rua de Saída (B -> C)
    float dx_out = conexoes[r_out.conexao_destino].pos_x - conexoes[r_out.conexao_origem].pos_x;
    float dy_out = conexoes[r_out.conexao_destino].pos_y - conexoes[r_out.conexao_origem].pos_y;

    // Normalização (tamanho 1)
    float len_in = std::sqrt(dx_in*dx_in + dy_in*dy_in);
    float len_out = std::sqrt(dx_out*dx_out + dy_out*dy_out);
    
    if (len_in == 0.0f || len_out == 0.0f) return 0.0f;

    dx_in /= len_in; dy_in /= len_in;
    dx_out /= len_out; dy_out /= len_out;

    // Produto Escalar (Dot Product) nos dá o cosseno do ângulo
    float dot = (dx_in * dx_out) + (dy_in * dy_out); 
    // dot = 1.0 (Reto perfeito, sem redução)
    // dot = 0.0 (Curva de 90 graus)
    // dot = -1.0 (Retorno em U)

    // Mapeamento linear simples: 
    // Se for reto, mantém a vel_maxima. Se for curva de 90 graus, cai para 4.0 m/s.
    float vel_segura = 4.0f + ((dot + 1.0f) / 2.0f) * (r_in.vel_maxima - 4.0f);
    
    // Nunca deixa a velocidade de transição ser maior que o limite da PRÓXIMA rua
    return std::min(vel_segura, r_out.vel_maxima);
}