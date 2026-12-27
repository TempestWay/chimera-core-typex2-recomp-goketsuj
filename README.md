# chimera-core-typex2-recomp-goketsuj

Port experimental de [typex2-recomp v0.10.7](https://github.com/PabloVSouza/typex2-recomp/tree/v0.10.7) para Gouketsuji Ichizoku Matsuri Senzo Kuyou no Chimera de 12/12 (414da0c9).

Não ofereço suporte nem me responsabilizo pelo uso do código.

## Uso

Instale `typex2-recomp-goketsuj.chimeraCore` em `cores`. No Chimera, crie um projeto, escolha o core e selecione o ZIP original de Gouketsuji Ichizoku - Senzo Kuyou for NESiCAxLive (2012). Mantenha a GPU OpenGL habilitada. O jogo começa com alguns segundos de tela preta durante o carregamento.

O ZIP precisa conter `game.exe` e `data/` na raiz. SHA-256 esperado de `game.exe` em hexadecimal

`fd7d43359c421bfdcdb229981596a2ae85d83c579b4059876f667d374f611f03`

O jogador 1 usa 5 para crédito, Enter para Start, setas para movimento, Z/X/C e A/S/D para B1 a B6. Configure o segundo jogador no Chimera. Os estados, os filmes de entradas e o avanço de quadro são controlados pelo Chimera. A gravação de arquivos na placa é desabilitada. O vídeo AVI de abertura fica fora desta compilação sem FFmpeg. Use a mesma versão do pacote para reproduzir Movies e estados. A renderização OpenGL pode variar entre drivers.

## Compilação e teste

O workflow `.github/workflows/core.yml` compila o runtime do Recomp 0.10.7 e os fontes de `gen/` para o miniBox d6750696. O artefato inclui IPA Gothic e as licenças. Os fontes gerados são específicos desta revisão do jogo. Mantenha o repositório privado.

Em Windows, `python test.py 1500 1250` cria um projeto temporário no Chimera de 12/12 com o arquivo ZIP e um Movie, avança 1.500 quadros e compara 12 imagens após restaurar o estado do quadro 1.250. Os caminhos de teste estão em `test.py`.
